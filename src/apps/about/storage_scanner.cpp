#include "storage_scanner.hpp"

#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <cstring>
#include <string>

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

struct Walker
{
    dev_t device;
    const std::atomic<bool>* cancel;
    StorageCategories categories;
    std::string root;

    bool cancelled() const
    {
        return cancel != nullptr && cancel->load(std::memory_order_relaxed);
    }

    // The whole subtree's regular-file bytes, on this device only. Used for
    // app bundles and backup directories, which count as one category whole.
    unsigned long long subtree_size(const std::string& path, int depth)
    {
        if (cancelled() || depth > 128)
        {
            return 0;
        }
        unsigned long long total = 0;
        DIR* dir = opendir(path.c_str());
        if (dir == nullptr)
        {
            return 0;
        }
        while (dirent* entry = readdir(dir))
        {
            if (cancelled())
            {
                break;
            }
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            {
                continue;
            }
            if (entry->d_type == DT_LNK)
            {
                continue;
            }
            const std::string child = path + '/' + entry->d_name;
            struct stat st;
            if (lstat(child.c_str(), &st) != 0 || st.st_dev != device)
            {
                continue;
            }
            if (S_ISDIR(st.st_mode))
            {
                total += subtree_size(child, depth + 1);
            }
            else if (S_ISREG(st.st_mode))
            {
                total += static_cast<unsigned long long>(st.st_size);
            }
        }
        closedir(dir);
        return total;
    }

    // The name of the last path component, and of its parent's.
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
        if (base_name(path) != "app")
        {
            return false;
        }
        const size_t slash = path.find_last_of('/');
        const std::string parent = slash == std::string::npos ? "" : path.substr(0, slash);
        return base_name(parent) == "flatpak";
    }

    void walk(const std::string& path, int depth)
    {
        if (cancelled() || depth > 128)
        {
            return;
        }
        const bool children_are_apps = children_count_whole_as_apps(path);
        DIR* dir = opendir(path.c_str());
        if (dir == nullptr)
        {
            return;
        }
        while (dirent* entry = readdir(dir))
        {
            if (cancelled())
            {
                break;
            }
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            {
                continue;
            }
            if (entry->d_type == DT_LNK)
            {
                continue;
            }
            const std::string child = path + '/' + entry->d_name;
            struct stat st;
            if (lstat(child.c_str(), &st) != 0 || st.st_dev != device)
            {
                continue;
            }
            if (S_ISDIR(st.st_mode))
            {
                if (is_app_bundle_dir(entry->d_name) || children_are_apps)
                {
                    categories.apps += subtree_size(child, depth + 1);
                }
                else if (is_backup_dir(entry->d_name))
                {
                    categories.backups += subtree_size(child, depth + 1);
                }
                else
                {
                    walk(child, depth + 1);
                }
            }
            else if (S_ISREG(st.st_mode))
            {
                const unsigned long long size = static_cast<unsigned long long>(st.st_size);
                if (is_app_image_file(entry->d_name))
                {
                    categories.apps += size;
                }
                else if (is_audio(entry->d_name))
                {
                    categories.music += size;
                }
                else if (is_movie(entry->d_name))
                {
                    categories.movies += size;
                }
                else if (is_photo(entry->d_name))
                {
                    categories.photos += size;
                }
            }
        }
        closedir(dir);
    }
};
} // namespace

StorageCategories scan_storage_tree(const char* root_path, const std::atomic<bool>* cancel)
{
    StorageCategories categories;
    struct stat root_stat;
    if (root_path == nullptr || lstat(root_path, &root_stat) != 0 || !S_ISDIR(root_stat.st_mode))
    {
        return categories;
    }
    Walker walker{root_stat.st_dev, cancel, categories, root_path};
    // No trailing slash, so root + "/opt" is "/opt" when the root is "/".
    while (walker.root.size() > 1 && walker.root.back() == '/')
    {
        walker.root.pop_back();
    }
    walker.walk(walker.root, 0);
    return walker.categories;
}
