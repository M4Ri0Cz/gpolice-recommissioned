# G-Police: Recommissioned development rules

Windows fork guidance: [BUILDING](../BUILDING.md), [Windows notes](docs/WINDOWS.md) and [CONTRIBUTING](../CONTRIBUTING.md) govern Windows GP1 changes. GP2/GPed and installers are separate scope. Keep original media, translated code, saves and privately supplied assets out of commits. Preserve unchanged public upstream source assets and attribution.

This repository is G-Police: Recommissioned, the active native Linux G-Police port. The parent project's
synced sources and the retired Wine/DLL restoration are read-only references.
Keep work local; do not configure a remote or publish without a user request.

## Documentation is part of completing a change

The user requires detailed, human-readable implementation documentation. Read
[the documentation policy](docs/DOCUMENTATION.md) and the relevant current guide
before changing a feature. Follow this rule for every implementation, repair,
configuration change, investigation and handover in this repository.

- Update the feature's current guide in the same change as its implementation.
  Explain the problem, resulting behaviour, how the implementation works, why
  the approach was chosen, important limits, and how it was validated. Describe
  the flow between components, rather than just listing changed filenames.
- Update affected controls, settings, README/index links and baseline status.
  Add a dated development entry linking the detailed guide and evidence. A
  journal entry or evidence JSON alone does not meet this requirement.
- Write connected prose for a reader who has not seen the conversation. Define
  technical terms, spell out units and defaults, and separate source facts,
  measured results, user observations and remaining hypotheses.
- Keep current guidance current. Preserve old hashes, failures, measurements
  and acceptance records as history; explicitly mark superseded instructions
  and link their replacement. Never silently rewrite an old test as a new pass.
- Record the checks actually run, their build/settings and limits. Build success
  is not visual acceptance. For documentation-only work, check facts, links and
  consistency; do not launch gameplay solely to claim a new runtime result.
- Before finishing, review documentation against the final diff, verify local
  links and source pointers, and report the updated guide and any unverified
  behaviour. If work is paused, document the exact checkpoint and outstanding
  work before stopping.

Depth should match the change. A small correction can be a clear paragraph in
an existing guide; a substantial subsystem needs architecture, ownership,
failure behaviour, performance and maintenance detail. Do not substitute terse
implementation fragments or a list of test counts for an explanation.

## Evidence and execution boundaries

Use the [documentation index](docs/README.md) and
[current native baseline](docs/NATIVE-BASELINE.md) for navigation. Historical
reports are evidence for their named build, not standing instructions to restore
old configuration or resume retired work. Preserve original media, user saves
and settings. Automated game checks use private offscreen displays, copied
saves/settings, hardware-free silent audio and owned-process cleanup. Do not
control the user's running game. Windows implementation, installers and full
campaign acceptance remain separate work unless explicitly requested.
