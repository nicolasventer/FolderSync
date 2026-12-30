# TODO

Remaining work for FolderSync. The current interface is in [README.md](README.md).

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
- [x] `--add {project}`: add a project to sync
- [x] `--remove {project}`: remove a project from the sync list
- [x] `--ignore {path}`: ignore a path inside a synced project
- [x] `--track {path}`: stop ignoring a path inside a synced project
- [x] Per-file last sync time and synced project list in the config
- [x] Honor `.gitignore`
- [x] Skip paths added with `--ignore`
- [x] `sync run`, `sync status`, `sync create`, and `sync reset` are accepted on the command line
- [x] `sync run` collects the files to sync
- [x] `sync create {path}` creates a project from the synced projects. See [Sync create](#sync-create).
- [x] `sync reset` clears `lastSyncTimeMap`

## To implement

- [x] Open each differing pair with the configured diff command (`$editor --diff $1 $2` by default). See [Sync run](#sync-run).
- [x] Interactive keys: `c` continue, `q` quit, `p` postpone. See [Sync run](#sync-run).
- [x] Save the last sync time when `c` is pressed. See [Sync run](#sync-run).
- [x] `run --non-interactive`: print each diff, delete, or create when it is found. See [Sync run](#sync-run).
- [x] `status`: list every file not yet synced

## Sync run

Sync run compares the copies of each relative path across `projectToSyncList`. One pass, no repeat, no per-file mode, and no merge. `lastSyncTimeMap` stores one `SyncData` per relative path: `lastSyncTime` in Unix epoch milliseconds, and `projectList` of the projects that were synced.

Only regular text files are collected. A file with a NUL byte is skipped. Every project shares one ignore list: `pathToIgnoreList`, then each project's `.gitignore` rules.

```text
for each project
  collect .gitignore paths and add them to the shared matchers
for each project
  collect text relative paths into one set
for each relative path
  for each project
    record the file mtime, or absent when the file is missing
for each relative path
  reference = newest copy among projects in projectList that still have the file
  if no such copy, reference = newest copy among all projects
  latestEpoch = newest mtime among all projects
  syncData = lastSyncTimeMap entry for this path, or none
  if syncData and lastSyncTime newer than latestEpoch --> remaining present copies unchanged
  for each project
    lastSyncTime newer than latestEpoch, project in projectList, copy present --> skip this project
    present, not reference, contents differ --> diff
    absent, no lastSyncTime or lastSyncTime older than reference --> create from reference
    absent, lastSyncTime newer than reference --> delete the existing copies
    absent, lastSyncTime equal to reference --> leave the sync time
    q --> stop, then print the log
    i --> ignore this path, write the config, newly synced
    p --> leave this project out of projectList
    c, d, n, skip, or nothing to ask --> add this project to projectList
  after the file walk, interactive and not ignored or quit --> lastSyncTime = now, write projectList, write the config
  every project skipped --> sync checked
  any p, or non-interactive with a project that is not already synced --> not synced
  otherwise --> newly synced
print sync checked, newly synced, not synced
```

The reference file is the newest existing file among projects already in that path's `projectList`. If no already synced project still has the file, the reference file is the newest file among every project. A tie keeps the first project in `projectToSyncList` order. The latest epoch is the newest existing mtime among every project. A diff is raised on a present copy that is not the reference path and whose bytes differ, including a newer copy from a project that is not in `projectList`. The saved command is expanded in one scan: `$editor` is the editor, `$1` and `$file` are the reference path, `$2` and `$otherFile` are the other path. Substituted paths are double-quoted.

When `SyncData` exists and `lastSyncTime` is newer than the latest epoch, a present copy is skipped when that project is in `projectList`. A missing copy is still visited. A newer copy causes already synced projects to be visited again. A project with no stored `SyncData` is visited. The reference file still includes skipped copies when those projects are in `projectList`. A path whose projects are all skipped counts as sync checked.

**Interactive diff.** Print the command and run it, then show `c: continue, p: post-pone, o: open diff, i: ignore, q: quit`.

- `c` accepts this diff. The project is added to the in-memory `projectList`.
- `p` leaves this project out of `projectList`. The other projects for this path are still visited. The path ends not synced.
- `o` runs the same diff command again and shows the same prompt.
- `i` inserts the relative path into `pathToIgnoreList` and writes the config immediately. The rest of this path is skipped. No sync time is set. The path counts as newly synced.
- `q` stops the run without counting the current path. Paths not reached are left out. The log is still printed.

**Deletion and creation.** For a missing copy, compare that project's `lastSyncTime` with the reference file. No sync time, or a sync time older than the reference file, is a creation: ask to copy the reference file into the project that lacks it. A sync time strictly newer than the reference file is a deletion: ask to delete each existing copy, once. A sync time equal to the reference file asks nothing and leaves the stored time unchanged.

Create prompt: `c: create, d: delete, n: do nothing, p: post-pone, o: open file, i: ignore, q: quit`.

Delete prompt: `d: delete, c: create, n: do nothing, p: post-pone, o: open file, i: ignore, q: quit`.

- `c` on create copies the latest file, creating parent directories. `c` on delete copies the latest file into the missing project that raised the delete proposal, then stops asking to delete the other copies for that missing project. The path walk continues so other missing projects can still be proposed.
- `d` on delete removes that existing copy. `d` on create switches to the delete proposal and asks to delete each existing copy. If any of those copies is removed, the rest of this relative path is skipped so a later missing project is not offered a create from a file that was just removed.
- `n` on delete does nothing. `n` on create changes no files. A later run skips a present copy that is in `projectList` while `lastSyncTime` is newer than the latest epoch. A missing copy is still visited and classified from `lastSyncTime` versus the reference file.
- `p` is the same postpone as on a diff.
- `o` opens the file already on disk (the copy that would be deleted, or the latest file that would be copied) and shows the same prompt again.
- `i` is the same ignore as on a diff.
- `q` is the same quit as on a diff.

`lastSyncTimeMap` is not written while the projects of a file are being checked. After the file walk, if the run is interactive and the path was not ignored or quit, `lastSyncTime` is the current timestamp and `projectList` is the projects that were not postponed. That `SyncData` is written once with the config. A project skipped as already synced, or finished with `c`, `d`, `n`, or nothing to ask, is in `projectList`. A postponed project is not.

**Non-interactive** (`--non-interactive`). Print each diff command, `delete <path>`, or `create <source> -> <dest>` when it is found. Do not run the diff, do not copy or delete, and do not ask for a key. Those paths count as sync checked and not synced. `SyncData` is not written. A path whose every present copy is skipped still counts as sync checked only.

At the end, including after `q`, print `sync checked`, `newly synced`, and `not synced`.

- sync checked: every path finished in this run
- newly synced: finished with `c`, `d`, `i`, `n`, or with nothing to ask
- not synced: finished with `p`, or printed in non-interactive mode and not already synced by `lastSyncTime`

A path skipped because every present copy is in `projectList` and `lastSyncTime` is newer than the latest epoch is sync checked, and it is not newly synced.

## Sync create

`sync create {path}` builds a new project from the current `projectToSyncList`. The path is resolved from the directory where the command started. A local config stores it relative to the config file's directory. A global config stores the absolute path. The command fails when `projectToSyncList` is empty, or when the resolved path is already in that list.

The scan uses the same collected text files, `.gitignore` rules, and `pathToIgnoreList` as sync run. The new folder is not part of that scan.

```text
for each collected relative path
  missing in at least one synced project --> skip
  present in every synced project, same content --> copy
  present in every synced project, contents differ --> write combineCommon
  after a write, copy the reference file mtime onto the new file, using the same synced-first reference file as sync run
add the new folder to projectToSyncList and write the config
```

`lastSyncTime` is left unchanged. A later `sync run` can still propose the skipped files.

## Sync status

`sync status` lists the paths `sync run` would diff, create, or delete, with the same scan, ignore rules, skip, and create/modify/delete classification. It does not prompt, copy, delete, or write the config.

```text
for each collected relative path
  lastSyncTime newer than latestEpoch, project in projectList, copy present --> skip this copy
  present, not reference, contents differ --> M
  absent, lastSyncTime newer than reference --> D on each remaining copy that still exists
  absent, lastSyncTime equal to reference --> leave unchanged
  absent, otherwise --> C
print one line per listed copy: M, C, or D, then the project copy path
print modified, created, deleted, already synced
nothing listed --> also print nothing to sync
```

`already synced` counts collected relative paths whose every project copy is skipped by `lastSyncTime`.
