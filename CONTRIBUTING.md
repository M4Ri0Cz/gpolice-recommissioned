# Contributing to the Windows fork

The Windows source scope covers GP1, GP2 and basic GPed. Follow the isolated
source preparation in [BUILDING.md](BUILDING.md) for all three components.
Start a focused `fix/<topic>` branch from `windows`, explain a reproducible
problem and include appropriate tests. Keep `main` and `beta-3` as clean
upstream references. Propose substantial architecture or scope changes in
Discussions first. Windows Setup and advanced GPed preview are outside this scope.

Use the [issue templates](https://github.com/M4Ri0Cz/gpolice-recommissioned/issues/new/choose).
Include build/commit, hardware/driver, actual graphics values, mission and steps.
Redact personal paths/usernames and unrelated applications from evidence. Never
upload disc images, original resources/executables, translated OEM code or saves.

Follow [BUILDING](BUILDING.md) and [the documentation policy](gp1/docs/DOCUMENTATION.md).
Explain behavior, ownership, failure paths and actual validation in the current
feature guide. Preserve all attribution and the license. A successful build is
not gameplay or independent QA acceptance. State checks skipped for missing
optional inputs. Never manually repair translated C: change its source hook or
reproducible project patch and regenerate it.

Preserve Windows guest ABI/error contracts, checked memory and file roots,
configuration atomicity and isolated profiles. Graphics work must respect GL
context ownership, copied command/job lifetimes and ordered shutdown. Use owned
silent displays/private data for automated tests, at most four compiler jobs
(one or two under load), and never alter another project's processes, system
settings or shared dependencies. Avoid unrelated refactoring.

Pull requests should describe the trigger, resulting behavior, reasoning, exact
targeted checks and remaining limits. Any public binary release needs a separate
content/dependency/license review; this source branch does not authorize
redistributing game data or optional artwork.

## Maintainer publication sequence

After final publication QA and explicit owner approval, push the `windows`
branch. The owner then sets `windows` as the GitHub default branch and checks
that the repository landing page shows this fork's README and that all three
forms appear: Windows Playtest Bug Report, Installation & Compatibility Issue,
and Feature Request. Issue forms are taken from the default branch, so their
presence on an unpushed/non-default branch is not live GitHub verification.
Keep `main` and `beta-3` as clean upstream branches. This documented sequence
does not authorize an automatic push, default-branch change or public release.
