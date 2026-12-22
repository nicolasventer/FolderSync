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
- [x] Per-file, per-project last sync time in the config
- [x] Honor `.gitignore`
- [x] Skip paths added with `--ignore`
- [x] `sync run`, `sync status`, and `sync create` are accepted on the command line
- [x] `sync run` collects the files to sync
- [x] `sync create {path}` creates a project from the synced projects. See [Sync create](#sync-create).

## To implement

- [x] Open each differing pair with the configured diff command (`$editor --diff $1 $2` by default). See [Sync run](#sync-run).
- [x] Interactive keys: `c` continue, `q` quit, `p` postpone. See [Sync run](#sync-run).
- [x] Save the last sync time when `c` is pressed. See [Sync run](#sync-run).
- [x] `run --non-interactive`: print each diff, delete, or create when it is found. See [Sync run](#sync-run).
- [ ] `status`: list every file not yet synced

## Sync run

Sync run compares the copies of each relative path across `projectToSyncList`. One pass, no repeat, no per-file mode, and no merge. `lastSyncTimeMap` stores one time per relative path and project, in Unix epoch milliseconds.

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
  latest = the copy with the greatest mtime
  for each project
    present, lastSyncTime newer than every existing copy --> skip this project
    present, older than latest, contents differ --> diff
    absent, no lastSyncTime or lastSyncTime older than latest --> create from latest
    absent, lastSyncTime newer than latest --> delete the existing copies
    absent, lastSyncTime equal to latest --> leave the sync time
    q --> stop, then print the log
    i --> ignore this path, write the config, newly synced
    p --> leave this project unmarked
    c, d, n, or nothing to ask, file still present --> set lastSyncTime to max(now, newest mtime + 1), write the config
    c, d, n, file still absent --> set lastSyncTime to the newest remaining mtime, write the config
  every project skipped --> sync checked
  any p, or non-interactive with an uncovered project --> not synced
  otherwise --> newly synced
print sync checked, newly synced, not synced
```

The latest copy is the existing file with the greatest modification time. A tie keeps the first project in `projectToSyncList` order. A diff is raised on a copy whose time is strictly older than that latest copy and whose bytes differ. The saved command is expanded in one scan: `$editor` is the editor, `$1` and `$file` are the older path, `$2` and `$otherFile` are the latest path. Substituted paths are double-quoted.

A project that still has the file is skipped when its stored `lastSyncTime` is strictly newer than every existing copy. A missing copy is not skipped. A project with no stored sync time is not skipped. Latest is still taken from every project, including skipped ones. A path whose projects are all skipped, or whose missing copies already have a sync time equal to the latest copy, counts as sync checked and is not written again.

**Interactive diff.** Print the command and run it, then show `c: continue, p: post-pone, o: open diff, i: ignore, q: quit`.

- `c` accepts this diff. The sync time for this project is written as soon as the project finishes.
- `p` leaves this project's `lastSyncTime` unchanged. The other projects for this path are still visited. The path ends not synced.
- `o` runs the same diff command again and shows the same prompt.
- `i` inserts the relative path into `pathToIgnoreList` and writes the config immediately. The rest of this path is skipped. No sync time is set. The path counts as newly synced.
- `q` stops the run without counting the current path. Paths not reached are left out. The log is still printed.

**Deletion and creation.** For a missing copy, compare that project's `lastSyncTime` with the latest copy. No sync time, or a sync time older than the latest copy, is a creation: ask to copy the latest file into the project that lacks it. A sync time strictly newer than the latest copy is a deletion: ask to delete each existing copy, once. A sync time equal to the latest copy asks nothing and leaves the stored time unchanged.

Create prompt: `c: create, d: delete, n: do nothing, p: post-pone, o: open file, i: ignore, q: quit`.

Delete prompt: `d: delete, c: create, n: do nothing, p: post-pone, o: open file, i: ignore, q: quit`.

- `c` on create copies the latest file, creating parent directories. `c` on delete copies the latest file into the missing project that raised the delete proposal, then stops asking to delete the other copies for that missing project. The path walk continues so other missing projects can still be proposed.
- `d` on delete removes that existing copy. `d` on create switches to the delete proposal and asks to delete each existing copy. If any of those copies is removed, the rest of this relative path is skipped so a later missing project is not offered a create from a file that was just removed.
- `n` on delete does nothing. `n` on create changes no files. If the project still has no file, its sync time is the newest modification time of the copies still on disk. A later run asks nothing while that time equals the newest copy. A later run asks to create when an existing copy is newer, and asks to delete once when a previously synced file has disappeared and that delete has not been answered yet.
- `p` is the same postpone as on a diff.
- `o` opens the file already on disk (the copy that would be deleted, or the latest file that would be copied) and shows the same prompt again.
- `i` is the same ignore as on a diff.
- `q` is the same quit as on a diff.

The sync time for a project is written as soon as that project finishes, when no answer for that project was `p` or `i`. A project that still has the file stores `max(now, newest mtime + 1)`. A project that still lacks the file stores the newest remaining modification time. A project with nothing to ask, and no `p` or `i`, is marked the same way as `c`, `d`, and `n`. A missing copy whose sync time already equals the latest copy is the exception: its stored time is left unchanged. Each `setSyncTime` is followed immediately by a write of the config.

**Non-interactive** (`--non-interactive`). Print each diff command, `delete <path>`, or `create <source> -> <dest>` when it is found. Do not run the diff, do not copy or delete, and do not ask for a key. Those paths count as sync checked and not synced. A path whose projects are already covered by `lastSyncTime` still counts as sync checked only.

At the end, including after `q`, print `sync checked`, `newly synced`, and `not synced`.

- sync checked: every path finished in this run
- newly synced: finished with `c`, `d`, `i`, `n`, or with nothing to ask
- not synced: finished with `p`, or printed in non-interactive mode and not already covered by `lastSyncTime`

A path skipped because every project's sync time is already newer is sync checked, and it is not newly synced.

## Sync create

`sync create {path}` builds a new project from the current `projectToSyncList`. The path is resolved from the directory where the command started. A local config stores it relative to the config file's directory. A global config stores the absolute path. The command fails when `projectToSyncList` is empty, or when the resolved path is already in that list.

The scan uses the same collected text files, `.gitignore` rules, and `pathToIgnoreList` as sync run. The new folder is not part of that scan.

```text
for each collected relative path
  missing in at least one synced project --> skip
  present in every synced project, same content --> copy
  present in every synced project, contents differ --> write combineCommon
  after a write, copy the latest source mtime onto the new file
add the new folder to projectToSyncList and write the config
```

`lastSyncTime` is left unchanged. A later `sync run` can still propose the skipped files.
