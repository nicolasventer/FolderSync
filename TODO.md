# TODO

Checklist for the target interface in [README.md](README.md).

## Implemented

- [x] `.folder_sync_config.json` in the working directory (local)
- [x] `.folder_sync_config.json` in the home directory (global)
- [x] `--local`: force the local file, even when a global file exists
- [x] `--cwd {path}`: force the local file in this directory
- [x] `--global`: force the global file
- [x] If neither flag is set: use the local file when it exists, otherwise the global file when it exists, otherwise create the local file
- [x] `edit`: open the config file in the editor
- [x] `--command`: editor command (default: `code`)
- [x] `--diff`: diff command (default: `$editor --diff $1 $2`)
- [x] `--add {folder}`: add a folder to sync
- [x] `--remove {folder}`: remove a folder from the sync list
- [x] `--ignore {path}`: ignore a path inside a synced folder
- [x] `--track {path}`: stop ignoring a path inside a synced folder
- [x] Per-file sync mode in the config: `auto`, `partial`, `manual`, and the last sync time
- [x] Honor `.gitignore`
- [x] Skip paths added with `--ignore`
- [x] `sync run`, `sync status`, and `sync confirm` are accepted on the command line
- [x] `sync run` collects the files to sync

## To implement

- [ ] `auto`: full copy
- [ ] `partial`: partial copy on already synced files; manual if the synced part changed
- [ ] `manual`: always a manual copy
- [ ] Write the snapshot under `tmp/folder_sync/{folder}/...` with a `.target` suffix
- [ ] Open it with the configured diff command (`$editor --diff $1 $2` by default)
- [ ] Interactive keys: `c` continue, `q` quit, `p` postpone
- [ ] Save the last sync time when `c` is pressed
- [ ] `run --non-interactive`: display all diff commands, with no need to press a key
- [ ] `status`: list every file not yet synced, or not yet confirmed synced
- [ ] `confirm`: mark `auto`, `partial`, and `manual` files as synced
