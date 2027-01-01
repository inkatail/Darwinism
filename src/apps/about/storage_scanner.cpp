#include "storage_scanner.hpp"

#include <dirent.h>
#include <fcntl.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <condition_variable>
#include <cstring>
#include <fstream>
#include <iterator>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
// The extension sets map the Spotlight UTI families the 10.9.5 categories
// come from: public.audio (Audio), public.movie/public.audiovisual
// (Movies), public.image (Photos). The exact per-UTI predicates inside mds
// are [UNKNOWN] (server-side, not in any installer binary), so these lists
// are the [INFERRED] Linux mapping. Matching is case-insensitive and a file
// lands in at most one category (first match wins).
bool has_extension(const char* name, const char* const* extensions, size_t count)
{
    const char* dot = std::strrchr(name, '.');
    if (dot == nullptr || dot[1] == '\0')
    {
        return false;
    }
    const char* ext = dot + 1;
    for (size_t i = 0; i < count; ++i)
    {
        if (strcasecmp(ext, extensions[i]) == 0)
        {
            return true;
        }
    }
    return false;
}

template <size_t N>
bool has_extension(const char* name, const char* const (&extensions)[N])
{
    return has_extension(name, extensions, N);
}

bool is_audio(const char* name)
{
    static const char* const extensions[] = {"mp3", "m4a", "aac", "flac", "ogg", "oga", "opus", "wav", "aif",
        "aiff", "m4p", "wma", "mid", "midi", "amr"};
    return has_extension(name, extensions);
}

bool is_movie(const char* name)
{
    static const char* const extensions[] = {"mp4", "m4v", "mov", "mkv", "avi", "mpg", "mpeg", "wmv", "flv",
        "webm", "ts", "m2ts", "m2v", "vob", "3gp", "3g2", "ogv", "divx"};
    return has_extension(name, extensions);
}

bool is_photo(const char* name)
{
    static const char* const extensions[] = {"jpg", "jpeg", "png", "gif", "tif", "tiff", "bmp", "heic", "heif",
        "raw", "cr2", "crw", "nef", "arw", "dng", "orf", "rw2", "psd", "svg"};
    return has_extension(name, extensions);
}

// Application bundles: a directory named *.app (the macOS bundle shape,
// com.apple.application) counts whole as Apps, and so does an AppImage
// file. So does a self-contained Linux application directory: the child
// directories of a Flatpak ".../flatpak/app" directory (each an installed
// application; the sibling "runtime" directory is not one) and the
// top-level directories of /opt (optional software prefixes). Package-
// managed Linux applications have no per-file signature a walk can see,
// so they stay in "Other" ([INFERRED] limitation; attributing them would
// need the dpkg/rpm database, a different data source).
bool is_app_bundle_dir(const char* name)
{
    const size_t length = std::strlen(name);
    return length > 4 && strcmp(name + length - 4, ".app") == 0;
}

bool is_app_image_file(const char* name)
{
    const char* dot = std::strrchr(name, '.');
    return dot != nullptr && strcasecmp(dot + 1, "appimage") == 0;
}

// Local backup/snapshot locations, mapped from what 10.9.5 counts as
// Backups: CSDiskSpaceGetRecoveryEstimate asks the mtmd daemon for the
// recoverable space of local Time Machine snapshots, and the System
// Information binary itself looks for a "Backups.backupdb" directory to
// flag a Time Machine disk. The Linux analogues are snapshot/backup
// directories; each counts whole as Backups ([INFERRED] mapping).
bool is_backup_dir(const char* name)
{
    return strcmp(name, "Backups.backupdb") == 0 || strcmp(name, ".snapshots") == 0
        || strcmp(name, "timeshift") == 0;
}

// The mounted parts of the root's own file system below the root: on Btrfs
// each subvolume (often /home) is a mount of its own with another st_dev, but
// its files fill the same disk.
std::set<std::string> own_mounts(const std::string& root)
{
    // Lines of /proc/self/mountinfo: "... MOUNT-POINT OPTIONS [TAGS] - TYPE SOURCE ...".
    struct Mount
    {
        std::string point, type, source;
    };
    std::vector<Mount> mounts;
    std::ifstream table("/proc/self/mountinfo");
    for (std::string line; std::getline(table, line);)
    {
        std::istringstream fields(line);
        Mount mount;
        std::string field;
        for (int i = 0; i < 4; ++i)
        {
            fields >> field;
        }
        fields >> mount.point;
        while (fields >> field && field != "-")
        {
        }
        fields >> mount.type >> mount.source;
        mounts.push_back(mount);
    }
    std::string source;
    for (const Mount& mount : mounts)
    {
        if (mount.point == (root.empty() ? "/" : root) && mount.type == "btrfs")
        {
            source = mount.source;
        }
    }
    std::set<std::string> points;
    for (const Mount& mount : mounts)
    {
        if (!source.empty() && mount.type == "btrfs" && mount.source == source)
        {
            points.insert(mount.point);
        }
    }
    return points;
}

// Walks the tree with a few threads, which share one list of folders to read.
// Reading the sizes of the files is what takes long, so a file is asked for
// its size only if its name, or the folder it is in, puts it in a category.
class Walker
{
  public:
    Walker(const std::string& root_path, dev_t device, const std::atomic<bool>* cancel_flag)
        : root(root_path), cancel(cancel_flag), mounts(own_mounts(root_path))
    {
        folders.push_back({root, device, Whole::None, 0});
    }

    StorageCategories run()
    {
        const unsigned count = std::clamp(std::thread::hardware_concurrency(), 1u, 4u);
        std::vector<StorageCategories> parts(count);
        std::vector<std::thread> threads;
        for (unsigned i = 1; i < count; ++i)
        {
            threads.emplace_back([this, &parts, i] { work(parts[i]); });
        }
        work(parts[0]);
        StorageCategories sum;
        for (std::thread& thread : threads)
        {
            thread.join();
        }
        for (const StorageCategories& part : parts)
        {
            sum.music += part.music;
            sum.movies += part.movies;
            sum.photos += part.photos;
            sum.apps += part.apps;
            sum.backups += part.backups;
        }
        return sum;
    }

  private:
    // A folder that counts whole as one category: an app or a backup.
    enum class Whole
    {
        None,
        Apps,
        Backups
    };
    struct Folder
    {
        std::string path;
        dev_t device;
        Whole whole;
        int depth;
    };

    const std::string root;
    const std::atomic<bool>* cancel;
    const std::set<std::string> mounts;
    std::mutex lock;
    std::condition_variable changed;
    std::vector<Folder> folders;
    int reading = 0;

    bool cancelled() const
    {
        return cancel != nullptr && cancel->load(std::memory_order_relaxed);
    }

    void work(StorageCategories& categories)
    {
        std::vector<Folder> found;
        std::unique_lock hold(lock);
        while (true)
        {
            changed.wait(hold, [this] { return !folders.empty() || reading == 0; });
            if (folders.empty())
            {
                return;
            }
            const Folder folder = std::move(folders.back());
            folders.pop_back();
            reading++;
            hold.unlock();
            found.clear();
            if (!cancelled())
            {
                read(folder, categories, found);
            }
            hold.lock();
            reading--;
            folders.insert(folders.end(), std::make_move_iterator(found.begin()), std::make_move_iterator(found.end()));
            changed.notify_all();
        }
    }

    // The name of the last path component.
    static std::string base_name(const std::string& path)
    {
        const size_t slash = path.find_last_of('/');
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }

    // Self-contained application directories, counted whole as Apps: the
    // children of a Flatpak ".../flatpak/app" directory and of the /opt
    // directly under the walk's root.
    bool children_count_whole_as_apps(const std::string& path) const
    {
        if (path == root + "/opt")
        {
            return true;
        }
        const size_t slash = path.find_last_of('/');
        return base_name(path) == "app" && slash != std::string::npos && base_name(path.substr(0, slash)) == "flatpak";
    }

    // The category a file's size goes to, or null for "Other".
    static unsigned long long* category(const char* name, Whole whole, StorageCategories& categories)
    {
        if (whole != Whole::None)
        {
            return whole == Whole::Apps ? &categories.apps : &categories.backups;
        }
        return is_app_image_file(name) ? &categories.apps
            : is_audio(name)           ? &categories.music
            : is_movie(name)           ? &categories.movies
            : is_photo(name)           ? &categories.photos
                                       : nullptr;
    }

    void read(const Folder& folder, StorageCategories& categories, std::vector<Folder>& found) const
    {
        const int descriptor = open(folder.path.empty() ? "/" : folder.path.c_str(),
            O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
        if (descriptor < 0)
        {
            return;
        }
        // Another file system begins here, unless it is a part of this one.
        struct stat here;
        if (fstat(descriptor, &here) != 0 || (here.st_dev != folder.device && mounts.count(folder.path) == 0))
        {
            close(descriptor);
            return;
        }
        DIR* dir = fdopendir(descriptor);
        if (dir == nullptr)
        {
            close(descriptor);
            return;
        }
        const bool children_are_apps = folder.whole == Whole::None && children_count_whole_as_apps(folder.path);
        while (const dirent* entry = readdir(dir))
        {
            if (cancelled())
            {
                break;
            }
            const char* name = entry->d_name;
            if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
            {
                continue;
            }
            struct stat status;
            unsigned char type = entry->d_type;
            const bool asked = type == DT_UNKNOWN;
            if (asked)
            {
                if (fstatat(descriptor, name, &status, AT_SYMLINK_NOFOLLOW) != 0)
                {
                    continue;
                }
                type = S_ISDIR(status.st_mode) ? DT_DIR : S_ISREG(status.st_mode) ? DT_REG : DT_LNK;
            }
            if (type == DT_DIR && folder.depth < 128)
            {
                const Whole whole = folder.whole != Whole::None        ? folder.whole
                    : is_app_bundle_dir(name) || children_are_apps ? Whole::Apps
                    : is_backup_dir(name)                          ? Whole::Backups
                                                                   : Whole::None;
                found.push_back({folder.path + '/' + name, here.st_dev, whole, folder.depth + 1});
            }
            else if (type == DT_REG)
            {
                unsigned long long* const sum = category(name, folder.whole, categories);
                if (sum != nullptr && (asked || fstatat(descriptor, name, &status, AT_SYMLINK_NOFOLLOW) == 0))
                {
                    *sum += static_cast<unsigned long long>(status.st_size);
                }
            }
        }
        closedir(dir);
    }
};
} // namespace

StorageCategories scan_storage_tree(const char* root_path, const std::atomic<bool>* cancel)
{
    struct stat root_stat;
    if (root_path == nullptr || lstat(root_path, &root_stat) != 0 || !S_ISDIR(root_stat.st_mode))
    {
        return {};
    }
    // No trailing slash, so root + "/opt" is "/opt" when the root is "/".
    std::string root = root_path;
    while (!root.empty() && root.back() == '/')
    {
        root.pop_back();
    }
    return Walker(root, root_stat.st_dev, cancel).run();
}
