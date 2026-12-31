# Packages in the OS X 10.9.5 installer

Which package holds what, so a binary, nib or picture can be found without unpacking everything. This page has names, counts and checksums only; nothing from the packages is in git.

Everything here is `[VERIFIED]` against the user-supplied installer on 2026-12-30 (package metadata, BOMs and full payload listings), unless labeled otherwise.

- Source: `Install OS X Mavericks.app/Contents/SharedSupport/InstallESD.dmg`, 5,331,539,506 bytes, SHA-256 `29b3487a2de846ea6c2015bdb9674c1e44df0ae725ce6110eee3f6be081d1f62`
- Version: 10.9.5, build 13F34 (from the `Distribution` in `SharedSupport/OSInstall.mpkg`)
- Location in the image: `OS X Install ESD/Packages/`. `BaseSystem.dmg` is one level up, in `OS X Install ESD/`.

## Look here first

| Looking for | Package |
|---|---|
| Finder, Dock, SystemUIServer, loginwindow, NotificationCenter, Spotlight; most menu extras | Essentials |
| System Preferences and all of `System/Library/PreferencePanes` | Essentials |
| Most of `/Applications` (iTunes, Mail, Calendar, Preview, TextEdit, Calculator, ...) | Essentials |
| Fonts, system sounds, user pictures, `ProKit.framework` | Essentials |
| Dashboard and its widgets; Activity Monitor, Console, Keychain Access, Grab and other utilities | AdditionalEssentials |
| **Executables** of AppKit, HIToolbox, CoreUI, QuartzCore, LoginUIKit, WindowServer, the kernel | BaseSystemBinaries |
| **Resources** of those frameworks: nibs, `ArtFile.bin`, `SArtFile.bin`, `Info.plist` | `BaseSystem.dmg` (declared by BaseSystemResources) |
| Desktop pictures, Flurry and other savers in `System/Library/Screen Savers` | MediaFiles |
| Photo collections for the screen saver (`Library/Screen Savers/Default Collections`) | Essentials |

## All packages

14 component packages and one metapackage. "Files" counts everything except folders; "Unpacked" is the sum of file sizes.

| Package | Download | Files | Unpacked | Main contents |
|---|---:|---:|---:|---|
| `Essentials.pkg` | 3218.1 MB | 228,058 | 6327.8 MB | Most of the system: apps, CoreServices, preference panes, fonts, sounds, frameworks not needed by the base system, dictionaries, translations |
| `AdditionalSpeechVoices.pkg` | 434.2 MB | 16 | 451.4 MB | The voices Alex and Vicki |
| `MediaFiles.pkg` | 345.5 MB | 403 | 360.1 MB | `Library/Desktop Pictures`, `System/Library/Screen Savers` |
| `BSD.pkg` | 304.9 MB | 40,787 | 1021.0 MB | Command-line tools, man pages, `Python.framework`, Emacs, Vim, `usr/share` text data |
| `BaseSystemBinaries.pkg` | 283.8 MB | 2,196 | 802.0 MB | Executables of the base system: kernel, core frameworks, extensions, `usr/lib`, some apps |
| `OxfordDictionaries.pkg` | 140.4 MB | 2,466 | 151.7 MB | Four Oxford dictionaries and thesauruses |
| `AdditionalEssentials.pkg` | 94.4 MB | 16,366 | 198.8 MB | Utilities, Dashboard, 16 widgets, Mac Help |
| `JavaEssentials.pkg` | 2.5 MB | 691 | 6.4 MB | Java launchers and stub frameworks, no Java runtime |
| `BaseSystemResources.pkg` | 2.3 MB | 35,243 | 428.8 MB | Only a list and scripts; **the files are in `BaseSystem.dmg`** |
| `AsianLanguagesSupport.pkg` | 1.1 MB | 508 | 3.4 MB | Input methods: Kotoeri, SCIM, TCIM, 50onPaletteServer |
| `X11redirect.pkg` | 0.6 MB | 316 | 3.9 MB | `X11.app` and stubs in `usr/X11`, no X server |
| `JavaTools.pkg` | 21 KB | 1 | 25 KB | `usr/share/java/Stubs/AppleJavaExtensions.jar` |
| `OSInstall.pkg` | 2 KB | 0 | - | Install scripts only |
| `OSUpgrade.pkg` | 1 KB | 0 | - | Empty; used only when upgrading a volume with an old NetInfo database |
| `OSInstall.mpkg` | 0.7 MB | - | - | `Distribution` (checks, choices, package list) and the installer's texts |

Identifiers are `com.apple.pkg.NAME`; the metapackage is `com.apple.mpkg.OSInstall`. The version is `10.9.0.1.1.1306847324`, except `10.9.0.1` for OSInstall and OSUpgrade and `10.9.0` for the metapackage. **These do not say 10.9.5**; use a bundle's own `Info.plist` or `version.plist` when a spec needs its version.

The `Packages` folder also has `InstallableMachines.plist`. `SharedSupport/OSInstall.mpkg` is a slightly different file from the one in the image: it names the version and build, and points at `InstallESD.dmg` instead of `BaseSystem.dmg`.

## Bundles split between packages

This is the usual trap: an app's folder may be in one package and its executable in another.

- `BaseSystemBinaries` and `BaseSystemResources` are two halves of the same bundles: executables in the first, `Info.plist`, nibs and pictures in the second.
- `Essentials` often adds further resources and translations to those bundles. A search of only one package looks complete but is not.
- In `CoreTypes.bundle`, Essentials holds 230 `.icns` files and the base system 37 `.icns` files; look in both.

| Bundle | Executable | `Info.plist` | Other resources |
|---|---|---|---|
| Safari | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg |
| Terminal | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg, Essentials, AdditionalEssentials |
| System Information | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg, Essentials |
| Disk Utility | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg, AdditionalEssentials, Essentials |
| Grapher | AdditionalEssentials | AdditionalEssentials | AdditionalEssentials, Essentials (translations) |
| Network Utility | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg |
| RAID Utility, Installer, DiskImageMounter | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg, Essentials |
| `AirPort.menu` | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg |
| `TextInput.menu` | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg, Essentials |
| AppKit, Carbon (HIToolbox), QuartzCore, CoreText | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg, Essentials |
| CoreUI, LoginUIKit, DisplayServices | BaseSystemBinaries | BaseSystem.dmg | BaseSystem.dmg |

This table covers the parts Darwinism is likely to need, not every split bundle; the index below has all of them.

`BaseSystemResources` lists 139 `.licns` files that are not in `BaseSystem.dmg`. Nothing is lost: each has an `.icns` of the same name elsewhere in the packages. `[INFERRED]` The `.licns` files are reduced icons.

About 1,160 paths are listed by more than one package. Their sizes are the same in each; their contents were not compared.

## Finding and taking out a file

**Everything is already unpacked** in `/mnt/ziom2/re-workspace/system/`, and `dev/re-tool find TEXT` searches it. It was checked against the lists of all packages: every file is there except the 139 `.licns` above. Five printer icons of `PrintCore.framework` are smaller than listed, because `BaseSystem.dmg` has reduced ones. Files that only the installer's own system has are in `recovery/`. The rest of this section is for doing it again, or on another machine.

The full index (path, package, file that holds it, size; tab-separated) is outside git at `/mnt/ziom2/re-workspace/pkg-inventory/index.tsv`. Copies of the packages are in `pkgs/` next to it.

```sh
cd /mnt/ziom2/re-workspace/pkg-inventory
grep -F 'NotificationCenter.app/Contents/MacOS' index.tsv
```

Take a file out of a package (the payload is a bzip2-compressed cpio archive):

```sh
7z x -txar -so pkgs/X11redirect.pkg Payload | lbzip2 -dc |
  bsdtar -xf - -C OUTPUT_FOLDER './Applications/Utilities/X11.app/Contents/Info.plist'
```

- `-txar` matters: without it 7-Zip shows most packages as a single `Payload~` and hides `PackageInfo`, `Bom` and `Scripts`.
- Paths in the index have no leading `./`; the archive needs it.
- Essentials is read from start to end for any file, so take out everything needed in one go.
- For rows marked `BaseSystem.dmg`, use `7z x BaseSystem.dmg 'OS X Base System/PATH'`.

To rebuild the index: `7z e InstallESD.dmg 'OS X Install ESD/Packages/*'`, list each payload with `bsdtar -tvf -`, and read `BaseSystemResources`' file list from its `Bom` (`bom.py` in the same folder).

## SHA-256

| Package | SHA-256 |
|---|---|
| `AdditionalEssentials.pkg` | `ea3068b7a697d28fa593ca986ae6f775b6dc5daefa1b9109227a2c00282b815c` |
| `AdditionalSpeechVoices.pkg` | `180bf5d180fb67b5d67d5b55d8631ebcde67304dcbf7af4bb39feab41e0f22cc` |
| `AsianLanguagesSupport.pkg` | `541347a3a8579d27a5bdc7c7dff6bcca7800383d5e4021d0c621e922e2dff713` |
| `BaseSystemBinaries.pkg` | `c62d8d444f8f205b652eeb172b553a7827dc79abfd8965a77885c4efbb6fd521` |
| `BaseSystemResources.pkg` | `815dd85cf3df922664c19ec45143db16fb08c8b57ff2df76a7cb52ab376e72e1` |
| `BSD.pkg` | `d25ee7d1e1725e21ccfe2c525e0f057b820f8a1da54c04112210ba7acbf54e87` |
| `Essentials.pkg` | `a0609f3d43e7cbe293af242b02dc21d5f7182642b8e21d1ef867f06b519308e7` |
| `JavaEssentials.pkg` | `99d9b8dbfd250b23d17c61ece6a62471a28a8dd225e63b72a744ac7b045cbbcc` |
| `JavaTools.pkg` | `34c61671fcb7cedb204cadea32e74bcc7bdca4b17e09c83ba44f50937261f429` |
| `MediaFiles.pkg` | `612ab9b00f9624af25d55cb245f9360470d2226255a5cddb1bc8a5474e45a51a` |
| `OSInstall.mpkg` | `67443b362b0cb707e4bb0609b167711fb30b0f923757cbe83d3dc98a6fba7a0b` |
| `OSInstall.pkg` | `daa929e9e59567b81d37207e8bde58cfbf964212509b00fcee8ccd7e14e3088a` |
| `OSUpgrade.pkg` | `527182bd97861034df4856f6d26ed395e8e19a62c1814b4ad33f93646f65c142` |
| `OxfordDictionaries.pkg` | `5381f84c9f37847dc891ce22ae4a25728b81d2cc9f4c6d2bab012ee3223f74fa` |
| `X11redirect.pkg` | `25e4ea51ae64d2c6cc01b4a6a1602da3a9872ea4c0a3f71e7815b96e2638b7d5` |
