# FolderSync

`FolderSync` compares a project to a saved snapshot and copies or reviews each file according to its sync mode. The interface below is the target design. What is not built yet is tracked in [`TODO.md`](TODO.md).

## Sync modes

Each file has one mode, stored in the JSON config:

- `auto`: full copy
- `partial`: partial copy on already synced files; manual if the synced part changed
- `manual`: always a manual copy

Ignored files are not stored in the JSON config.

## Config

Config is JSON.

- `.folder_sync_config.json` in the current working directory (local)
- `.folder_sync_config.json` in the home directory (global)

`--local` forces the local file, even when a global file exists. `--cwd {path}` sets the directory of the local config file. `--global` forces the global file. `--cwd` cannot be combined with `--global`. If neither `--local` nor `--global` is set, use the local file when it exists, otherwise the global file when it exists, otherwise create and save the local file.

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

An editor or diff command on the command line replaces the saved command. An empty saved command is set to `code` or `$editor --diff $1 $2`.

Paths listed in `.gitignore` are skipped, along with paths added with `--ignore`.

## Usage

```bash
folder_sync --local config --add my_project
folder_sync --local config --edit
folder_sync --local sync status
folder_sync --global sync run
folder_sync --local sync create my_new_project
```

### `config`

```text
--edit                  open the config file in the editor
--editor-command        editor to use (default: code)
--diff-command          diff command (default: $editor --diff $1 $2)
--add {project}         add a project to sync
--remove {project}      remove a project from the sync list
--ignore {path}         ignore a path inside a synced project; stored relative to that project
--track {path}          stop ignoring a path inside a synced project
```

### `sync`

```text
run                     sync the projects
    --non-interactive   print every diff command, without prompts
status                  list files not yet synced
create {path}           create a project from the synced projects
```

`sync create {path}` reads `{path}` from the directory where you started the command, with the same local and global storage rules as `config --add`. It fails when `projectToSyncList` is empty, or when the path is already in that list. It creates the folder, writes files, then adds the folder to `projectToSyncList`.

Only collected text files are considered, with the same `.gitignore` and `--ignore` rules as `sync run`. A file missing from at least one synced project is not created. A file present in every synced project is copied when every copy has the same content, otherwise it is written with `combineCommon`. A later `sync run` can still propose the skipped files.

Interactive sync waits for a key:

- `c`: continue, and save the last sync time at that moment
- `q`: quit
- `p`: postpone

For a project `my_project`, the diff opens the last snapshot against the working file:

```text
code --diff tmp/folder_sync/my_project/my_sub_folder/file.target my_sub_folder/file.cpp
```

## Build

### Clone the repository:

```bash
git clone https://github.com/<your-user>/<your-repo>.git
cd <your-repo>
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

The binary is `build/folder_sync` (`build\folder_sync.exe` on Windows).

## License

This project is licensed under the MIT License.
See [`LICENSE`](LICENSE) for details.
