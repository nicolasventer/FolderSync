# TODO

Checklist for the target interface described in [README.md](README.md).

## Per-file sync mode

Each file has one mode, stored in the JSON config:

- [ ] `auto`: full copy
- [ ] `partial`: partial copy on already synced files; manual if the synced part changed
- [ ] `manual`: always a manual copy

Ignored files are not stored in the JSON config.

## Config files

Config is stored as JSON.

- [ ] `.folder_sync_config.json` in the current working directory (local)
- [ ] `.folder_sync_config.json` in the home directory (global)
- [ ] `--local`: force the local file, even when a global file exists
- [ ] `--cwd {path}`: force the local file in this directory (same rules as `--local`)
- [ ] `--global`: force the global file
- [ ] If neither flag is set: use the local file when it exists, otherwise the global file when it exists, otherwise the local file (create and save local)

## `config`

- [ ] `--edit`: open the config file in the specified editor
- [ ] `--editor-command`: specify the editor (default: `code`)
- [ ] `--diff-command`: specify the diff command to open (default: `$editor --diff $1 $2`)
- [ ] `--add {folder}`: add a folder to the list of folders to sync
- [ ] `--remove {folder}`: remove a folder from the list of folders to sync
- [ ] `--ignore {path}`: add a folder or file to the list of ignored paths for the sync
- [ ] `--track {path}`: remove a folder or file from the list of ignored paths for the sync

## `sync`

- [ ] `run`: sync the folders
- [ ] `status`: list every file not yet synced, or not yet confirmed synced
- [ ] `confirm`: confirm that all files are now synced (update status of `auto`, `partial`, and `manual`)
- [ ] `run --non-interactive`: display all diff commands, with no need to press `c` (continue), `q` (quit), or `p` (postpone)
- [ ] Interactive keys: `c` continue, `q` quit, `p` postpone
- [ ] Save the last sync time at the moment `c` is pressed

## Ignore rules

- [ ] Honor `.gitignore`
- [ ] Also skip paths added with `--ignore`, and stop skipping them when `--track` removes them

## Diff

Show the sync diff (what will be changed).

For a project folder `my_folder`, open the last snapshot against the working file:

```text
code --diff tmp/folder_sync/my_folder/my_sub_folder/file.target my_sub_folder/file.cpp
```

- [ ] Write the snapshot under `tmp/folder_sync/{folder}/...` with a `.target` suffix
- [ ] Open it with the configured diff command (`$editor --diff $1 $2` by default)
