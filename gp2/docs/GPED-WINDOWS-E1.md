# Windows GPed E1 — project storage

E1 builds on the accepted E0 commit. It ports the storage layer for loose
`.gped` maps and portable `project.gpedproject` folders. The document formats
and recovery journal remain compatible. The Windows module is imported only
on Windows; Linux keeps flock, no-follow reads and directory fsync.

On Windows the writer opens a persistent `.gped-lock` file with exclusive
sharing. A second writer receives a retryable error. Closing the handle or
terminating the owner releases the lock. The pathname remains so cooperating
processes always lock the same file. Reads reject links and reparse points,
check the final opened handle and bound file size. The existing regular-file
and hard-link checks still apply. The lock protects cooperating writers.
Directory path checks do not provide isolation against a separate process
concurrently renaming or substituting ancestors.

A loose save flushes its temporary file and uses a same-directory Unicode
replacement. The portable writer first records old bytes and their hashes,
then moves the completed journal into place. It checks hashes before writing
and publishes the manifest last. Recovery checks the complete journal before
restoring any files. A file with an unexpected hash leaves the journal in
place for manual repair. A process stopped before journal publication can
leave a private staging directory. Windows uses MoveFileExW write-through
for publication. The process-kill tests do not establish power-loss durability.

## Verification

Run the following from the E1 checkout with `WOJ_CUE` and `GPED_GP1_DATA`
set to authorized local PAL GP2 and PC OEM GP1 sources. Stage the accepted
S3 cockpit completion assets in the ignored `gp2/assets/cockpit` directory.
The fixture uses the existing map validator and needs no editor UI or game.

```powershell
python -B -X utf8 gp2/verification/gped-windows-e1.py local/e1-evidence/projects
```

Developer verification used a Czech/CJK project path, loaded loose and
portable maps after editing and restoring them, and compared the resource
and sidecar bytes after recovery. A separate process attempted the same
writer lock. Four child exits covered before and after journal publication,
midway through the file set and before the manifest. The test rejected an
external modification, a real directory junction, traversal, reserved names,
alternate streams, malformed JSON, a size limit and a read-only loose file.
A deny-write directory ACL, UI undo/redo integration, Linux runtime and
filesystem power-loss behavior remain unverified. E2 workspace work and
later player, preview and distribution stages are outside this result.

## GE1-QA-01 — private snapshot replacement

An existing private snapshot between 64 and 100 MiB could load successfully
and fail on the next save. The Windows pre-read had inherited the generic
resource limit. The loose-map caller now shares its explicit 8 MiB ordinary
and 100 MiB private limits across load, save and the guarded pre-read. The
storage backend and resource, manifest, recovery and metadata limits remain
unchanged.

The developer regression uses a valid 70 MiB JSON snapshot padded with
whitespace. It exercises production load, replacement and reopen, then
checks refusal and file preservation above the private and ordinary limits.
Run `gp2/verification/gped-ge1-qa01.py` with the same media settings and a
private scratch directory. Independent delta QA is pending.
