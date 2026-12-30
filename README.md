# FolderSync

`FolderSync` keeps text files aligned across a list of project folders. It compares the copies of each relative path, opens diffs, and can copy, delete, or create files. Config is stored in `.folder_sync_config.json`.

## Config

Config is JSON. The saved fields are `editorCommand`, `diffCommand`, `projectToSyncList`, `pathToIgnoreList`, and `lastSyncTimeMap`. `lastSyncTimeMap` stores one `SyncData` per relative path: `lastSyncTime` is a Unix-epoch millisecond timestamp, and `projectList` is the projects that were synced for that path.

- `.folder_sync_config.json` in the current working directory (local)
- `.folder_sync_config.json` in the home directory (global)

`--local` forces the local file, even when a global file exists. `--cwd {path}` sets the directory of the local config file. `--global` forces the global file. `--cwd` cannot be combined with `--global`. If neither `--local` nor `--global` is set, use the local file when it exists, otherwise the global file when it exists, otherwise the local file.

`--add` and `--remove` read a relative path from the directory where you started the command. Started in `repo/app`:

```bash
folder_sync --cwd ../other config --add my_project
```

`my_project` is `repo/app/my_project`. The config file is `repo/other/.folder_sync_config.json`, and it stores `../app/my_project`. The same `--add` with `--global` stores the absolute path of `repo/app/my_project` in the home config.

An absolute `--add` or `--remove` path is taken as written. A local config stores it relative to the config file's directory. A global config stores the absolute path.

`--ignore` and `--track` read a path the same way, then turn it into an absolute path. That absolute path must start with a project path already stored in the sync list, including a project added earlier in the same command. The config stores the remainder, relative to that project. Projects are checked in lexicographic order, so a parent project is used before a project inside it. If no stored project is a prefix, the command fails and the config is not saved.

Started in `repo/app`, with only `my_project` in a global config:

```bash
folder_sync --global config --ignore my_project/skip_me
```

The home config stores `skip_me`. A local config stores that project as a relative path, such as `../app/my_project`. That relative path is not a prefix of the absolute ignore path, so the same `--ignore` fails.

An editor or diff command on the command line replaces the saved command. An empty saved command is set to `code` or `$editor --diff $1 $2`. The saved diff command expands `$editor`, `$1` and `$file`, and `$2` and `$otherFile`. Substituted paths are double-quoted.

Paths listed in `.gitignore` are skipped, along with paths added with `--ignore`. Each project's `.git` directory is skipped as well. Only regular text files are collected; a file with a NUL byte is skipped.

## Usage

```bash
folder_sync --local config --add my_project
folder_sync --local edit
folder_sync --global sync run
folder_sync --local sync status
folder_sync --local sync create my_new_project
folder_sync --local sync reset
```

### `edit`

```text
--command {editor}      editor used to open the config file (default: code)
--diff {command}        diff command
```

`edit` opens the resolved `.folder_sync_config.json`: the local file when it exists, otherwise the global file when it exists, otherwise the local file. `--local` and `--global` force that file. If the resolved file does not exist, it is created first.

### `config`

```text
--command {editor}      replace the saved editor command (default: code)
--diff {command}        replace the saved diff command (default: $editor --diff $1 $2)
--add {project}         add a project to sync
--remove {project}      remove a project from the sync list
--ignore {path}         ignore a path inside a synced project; stored relative to that project
--track {path}          stop ignoring a path inside a synced project
```

`--add`, `--remove`, `--ignore`, and `--track` can be repeated, and each value can be a comma-separated list.

### `sync`

```text
run                     sync the projects
    --non-interactive   print every diff, delete, or create, without prompts
status                  list unsynced project copies
create {path}           create a project from the synced projects
reset                   clear lastSyncTimeMap
```

`sync reset` empties `lastSyncTimeMap` and writes the config. The other saved fields stay as they are. A later `sync run` then visits every collected path again.

## Sync run

`sync run` walks every collected relative path once. The reference file is the newest existing file among projects already in that path's `projectList`. If no already synced project still has the file, the reference file is the newest file among every project. A tie keeps the first project in `projectToSyncList` order. The latest epoch is the newest existing mtime among every project, including projects that are not in `projectList`.

When `SyncData` exists and `lastSyncTime` is newer than that latest epoch, a present copy is skipped when that project is in `projectList`. A missing copy is still visited. A newer copy causes already synced projects to be visited again. A project with no stored `SyncData`, or a project that is not in `projectList`, is visited.

For each remaining project:

- An existing copy whose bytes differ from the reference file opens a diff. That includes a newer copy from a project that is not in `projectList`.
- A missing copy with no `lastSyncTime`, or with a `lastSyncTime` older than the reference file, is a creation: the reference file is proposed for copy into that project.
- A missing copy whose `lastSyncTime` is newer than the reference file is a deletion: each existing copy is proposed for delete.
- A missing copy whose `lastSyncTime` equals the reference file is left unchanged.

`sync run` passes the reference file as `$1` / `$file` and the other copy as `$2` / `$otherFile`. The other copy may be newer than the reference file. For projects `left` and `right`, with `left/file.cpp` chosen as the reference file:

```text
code --diff "left/file.cpp" "right/file.cpp"
```

Interactive sync prints each diff, create, or delete. A diff is opened, then a key is requested. Create and delete wait for a key without opening a file first.

Diff:

```text
c: continue, p: post-pone, o: open diff, i: ignore, q: quit
```

Create:

```text
c: create, d: delete, n: do nothing, p: post-pone, o: open file, i: ignore, q: quit
```

Delete:

```text
d: delete, c: create, n: do nothing, p: post-pone, o: open file, i: ignore, q: quit
```

- `c` on a diff accepts it. `c` on create copies the reference file. `c` on delete copies the reference file into the missing project that raised the delete proposal.
- `d` on delete removes that existing copy. `d` on create switches to the delete proposal.
- `n` on delete does nothing. `n` on create changes no files. A later run skips a present copy that is in `projectList` while `lastSyncTime` is newer than the latest epoch. A missing copy is still visited and classified from `lastSyncTime` versus the reference file.
- `p` leaves this project out of `projectList`. The other projects for this path are still visited.
- `o` runs the same diff again, or opens the file already on disk, then shows the same prompt.
- `i` inserts the relative path into `pathToIgnoreList` and writes the config immediately. The rest of this path is skipped.
- `q` stops the run. The log is still printed.

`lastSyncTimeMap` is not written while the projects of a file are being checked. After that file walk, if the run is interactive and the path was not ignored or quit, FolderSync stores `lastSyncTime` as the current timestamp and `projectList` as the projects that were not postponed, then saves the config once.

`--non-interactive` prints each diff command, `delete <path>`, or `create <source> -> <dest>` when it is found. Files stay unchanged, and no key is requested.

At the end, including after `q`, FolderSync prints `sync checked`, `newly synced`, and `not synced`.

## Sync status

`sync status` uses the same scan, ignore rules, skip, and create/modify/delete classification as `sync run`. It lists the paths `sync run` would diff, create, or delete. It does not prompt, open diffs, copy, delete, or write the config.

A present copy is skipped when `lastSyncTime` is newer than the latest mtime and that project is in `projectList`. A missing copy is still visited and classified from `lastSyncTime` versus the reference file. Each remaining unsynced action is printed on its own line:

```text
M right/changed.txt
C left/added.txt
D left/removed.txt
```

- `M` in yellow: the copy exists, is not the reference file, and its bytes differ from the reference, so `sync run` would open a diff
- `C` in green: the project is missing the file, and `sync run` would propose creating it
- `D` in red: a remaining copy that `sync run` would propose deleting, the same path `handleDeletion` prints

A missing copy whose `lastSyncTime` equals the reference file is left unchanged, matching `sync run`.

After the list, FolderSync prints `modified`, `created`, `deleted`, and `already synced`. `already synced` counts collected relative paths whose every project copy is skipped by `lastSyncTime`. When no copy is listed, it also prints `nothing to sync`.

## Sync create

`sync create {path}` reads `{path}` from the directory where you started the command, with the same local and global storage rules as `config --add`. It fails when `projectToSyncList` is empty, or when the path is already in that list. It creates the folder, writes files, then adds the folder to `projectToSyncList`.

Only collected text files are considered, with the same `.gitignore` and `--ignore` rules as `sync run`. A file missing from at least one synced project is not created. A file present in every synced project is copied when every copy has the same content, otherwise it is written with `combineCommon`. See [`src/utils/diff/README.md`](src/utils/diff/README.md) for that merge. After a write, the reference file modification time is copied onto the new file, using the same synced-first reference file as `sync run`. `lastSyncTime` is left unchanged. A later `sync run` can still propose the skipped files.

## Build

### Clone the repository:

```bash
git clone https://github.com/nicolasventer/FolderSync.git
cd FolderSync
```

### Linux

Ninja is required:

```bash
sudo apt-get install -y ninja-build
```

### Build the project:

_Change `.bat` to `.sh` for Linux._

```bash
./init.bat
./build.bat
```

The binary is `build/folder_sync` (`build\folder_sync.exe` on Windows). `build.bat` and `build.sh` also copy it to the repository root.

## License

This project is licensed under the MIT License.
See [`LICENSE`](LICENSE) for details.
