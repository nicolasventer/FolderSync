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
- [x] Per-file last sync time in the config
- [x] Honor `.gitignore`
- [x] Skip paths added with `--ignore`
- [x] `sync run`, `sync status`, and `sync confirm` are accepted on the command line
- [x] `sync run` collects the files to sync

## To implement

- [ ] Open each differing pair with the configured diff command (`$editor --diff $1 $2` by default). See [Sync run](#sync-run).
- [ ] Interactive keys: `c` continue, `q` quit, `p` postpone. See [Sync run](#sync-run).
- [ ] Save the last sync time when `c` is pressed. See [Sync run](#sync-run).
- [ ] `run --non-interactive`: print each diff, delete, or create when it is found. See [Sync run](#sync-run).
- [ ] `status`: list every file not yet synced, or not yet confirmed synced

## Sync run

Sync run compares the copies in the synced folders. A diff uses the saved command (`$editor --diff $1 $2` by default), with `$file` and `$otherFile` as the two paths. Sync run has no per-file mode and no merge.

Interactive mode prints and runs each diff as soon as it is found, then waits for a key. Non-interactive mode prints each diff, delete, or create as soon as it is found. One pass, and the lines are not stored.

A folder that has been synced stays a source for the others. In interactive mode the full pass runs again when a pass updates a sync time, so a folder just synced is used while syncing the remaining folders. The repeat stops when a pass changes nothing.

```text
repeat
  for each $folder
    for each $file
      if sync time newer than file time --> continue
      for each $otherFile newer than $file
        if same --> continue
        if interactive
          print and execute the diff now
          wait for c, p, q
          q --> stop
          c --> update sync time
          p --> continue
        else
          print the diff command
    if a containing folder's update time is newer than the sync time
      if a stored file is now missing --> deletion
      if a file is new --> creation
      if interactive
        deletion: ask to delete (y / n / o)
        creation: ask to create (y / n / o)
        y --> apply it and update sync time
        n --> skip
        o --> open the existing file, then ask again
      else
        print the delete or create line
  if interactive
    if no sync time was updated --> stop
  else
    stop
```

For each folder in `folderToSyncList`, walk each file that `sync run` already collects (regular files, `.gitignore` and `--ignore` applied).

- If that file's `lastSyncTime` is newer than the file's modification time, skip it for this visit. Skipping it here does not remove it from the `$otherFile` side. When the loop is on folder B, a copy in folder A that has already been synced is still a candidate, and it is used when that copy is newer than B's file.
- Otherwise, for each other synced folder, take the file at the same relative path. If that other copy's modification time is newer than this file's, and the two contents differ, that pair is a diff. Identical contents are skipped.

**Interactive diff.** Print the command and run it immediately. Then show `c: continue, p: post-pone, q: quit`.

- `q` stops the whole sync.
- `c` sets `lastSyncTime` to now on the `FileData` for that folder and relative path. Later files in this pass already see it. If this pass updates any sync time, the full loop starts again so folders visited earlier can use it.
- `p` leaves `lastSyncTime` unchanged. A pass that only postpones does not start again.

**Deletion and creation.** A directory listing misses a removed file, and a new name shows up only as a directory change. A directory's update time changes when a child is added or removed. When that update time is newer than the sync time:

- A path stored in `folderDataMap` that is gone is a deletion. Ask to delete the copy that still exists in another synced folder.
- A file that is present here and absent from another synced folder, and was not stored there, is a creation. Ask to create it in the folder that does not have it.

Interactive prompt: `y` / `n`, or `o` to open.

- `y` applies it. Delete removes the remaining copy. Create copies the new file into the folder that lacks it. Then set the sync time, the same way `c` does, so this pass can start again.
- `n` skips it and does not change the sync time. A pass that only answers `n` does not start again.
- `o` opens the existing file (the copy that would be deleted, or the new file that would be copied), then asks `y` / `n` / `o` again.

**Non-interactive** (`--non-interactive`). One pass. Print each diff command and each delete or create line when it is found. Do not store them, do not run them, and do not ask for a key.

### Notes

- `$otherFile` is the same relative path in another synced folder. "Newer" is that copy's modification time compared with this file's modification time. The diff is raised while visiting the older file.
- "Same" means the file contents are equal.
- "Sync time newer than file time" is strict: `lastSyncTime` greater than the file modification time. A file with no stored sync time is not skipped.
- The repeat is interactive only. Syncing A updates A's sync time. The next pass, while syncing B, uses A's copy as `$otherFile`. The loop stops when a pass updates no sync time.
- The deletion check uses the parent directory's modification time against the sync time of the stored paths in that directory. The sync time is the stored per-file `lastSyncTime`.
- `o` opens the file that is already on disk. It does not apply the delete or the create.
