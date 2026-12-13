# AtlasFish 0.5.4

- Include the upstream Expat fixes for CVE-2026-137951, CVE-2026-137992,
  CVE-2026-139881, CVE-2026-141595 and CVE-2026-141596.
- Retain current-position route defaults and editable endpoints during planning
  and native or public transport guidance.
- Swap origin and destination in planning and guidance; online transit searches again for the reversed journey.
- Rank matching saved-place labels before map results, with a remembered search switch.
- Use neutral package metadata and check RPM headers as well as installed files.
- Provide the current application source, pinned build inputs and release checks.

See the repository's known issues and installation guide for current limitations
and package requirements.

Validated on Jolla Phone (2026), Sailfish OS 5.2.0.22: installation, launch, maps,
routing and voice reported working. The ARM64 RPM retains the tested bytes.

The release includes the application source kit, checksum and accompanying
speech source/licence materials. See THIRD_PARTY_NOTICES.md for component terms.
The public repository starts with this reviewed release; earlier history is
retained privately.
