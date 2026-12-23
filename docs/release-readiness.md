# Release process

Build each release from reviewed source, pinned dependencies and the matching
native ARM64 package. Retain the source manifest, package checksum and validation
evidence used for publication.

## Review

1. Run the relevant regression checks and native SDK build.
2. Check linked dependency revisions, archive hashes and native API results.
3. Scan the final RPM headers and decompressed payload for credentials, personal
   metadata, unexpected paths, permissions and package scripts.
4. Review dependency advisories, bundled speech assets, source availability and
   third-party licence notices. Resolve findings or document their applicability.
   Run `python3 audit_provenance.py`; refresh the file inventory against the
   pinned native port when managed sources change.
5. Record the device, OS, exact package and tested features. Update the user guides,
   changelog, known issues and validation record.

Private marker lists, full build logs, SDK checkouts and device data are local
review inputs. Exclude them from release assets. Keep third-party notices intact.

## Publish

Use the project commit identity in [Contributing](../CONTRIBUTING.md). Verify the
branch head and reviewed source manifest before creating a version tag.

Prepare a draft release with the RPM, its SHA-256 file and a source kit exported
from the tagged tree. Include the required third-party source and notices for all
bundled components, including `docs/provenance.md` and `docs/provenance.tsv`.
Compare every uploaded file with the local copy before publishing. Use a
numeric version tag matching the RPM. Mark stable releases as latest and use
the GitHub prerelease flag for test builds. The [maintainer ZIP workflow](../BUILDING.md#publishing-the-060-8-stable-release)
builds locally, fast-forwards the default branch and verifies the draft before
publication.

Use a new version for a corrected package. Do not replace existing release assets
or move an existing tag. Future commits and releases accumulate normally in the
public repository.

## Repository history

The public `newuser124531/atlasfish` project starts with one reviewed source
commit and release 0.5.4. Earlier development history and releases are retained
in the private `newuser124531/atlasfish-private` repository.

Update older development checkouts deliberately:

```bash
git remote set-url origin https://github.com/newuser124531/atlasfish-private.git
```

Use a fresh clone of `newuser124531/atlasfish` for public development. Reusing the
original repository name disables the old redirect; an unchanged remote now
addresses the new public project.
