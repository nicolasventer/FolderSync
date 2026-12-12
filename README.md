# FolderSync

`FolderSync` compares a project folder to a saved snapshot and copies or reviews each file according to its sync mode. The interface below is the target design. What is not built yet is tracked in [`TODO.md`](TODO.md).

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

`--local` forces the local file, even when a global file exists. `--global` forces the global file. If neither flag is set, use the local file when it exists, otherwise the global file when it exists, otherwise create and save the local file.

Paths listed in `.gitignore` are skipped, along with paths added with `--ignore`.

## Usage

```bash
folder_sync --local config --add my_folder
folder_sync --local config --edit
folder_sync --local sync status
folder_sync --global sync run
```

### `config`

```text
--edit                  open the config file in the editor
--editor-command        editor to use (default: code)
--diff-command          diff command (default: $editor --diff $1 $2)
--add {folder}          add a folder to sync
--remove {folder}       remove a folder from the sync list
--ignore {path}         ignore a folder or file
--track {path}          stop ignoring a folder or file
```

### `sync`

```text
run                     sync the folders
    --non-interactive   print every diff command, without prompts
status                  list files not yet synced, or not yet confirmed
confirm                 mark auto, partial, and manual files as synced
```

Interactive sync waits for a key:

- `c`: continue, and save the last sync time at that moment
- `q`: quit
- `p`: postpone

For a project folder `my_folder`, the diff opens the last snapshot against the working file:

```text
code --diff tmp/folder_sync/my_folder/my_sub_folder/file.target my_sub_folder/file.cpp
```

## Build

### Clone the repository:

```bash
git clone https://github.com/<your-user>/<your-repo>.git
cd <your-repo>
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
