# Release a tested candidate

## Repository setup

After the owner pushes the project, enable Actions and protect the default branch. Configure repository variables CFW_SDK_URL and CFW_SDK_SHA256 for a pinned, authorized download accessible without credentials. Both values are visible to pull requests. Keep firmware and private URLs off hosted runners.

Before enabling publication, configure the GitHub environment `cic-release` with required trusted reviewers and restrict deployment to the protected default branch. GitHub can create an unprotected environment when one is missing. Only after confirming these rules, set the repository variable `CIC_RELEASE_ENABLED` to `true`. If reviewer protection is unavailable, leave publication disabled and use dry runs only.

## Hardware record

Download the **candidate** artifact from a successful default-branch push. Extract the artifact wrapper and run `make verify CANDIDATE=path/to/candidate` on the folder containing metadata.json. Compare the ZIP digest to the run summary. Use that exact ZIP for testing.

Keep a dated record with the tester, firmware, CFW runtime, commit SHA, version, workflow run ID, artifact ID, ZIP SHA-256 and the result of each check. With the vehicle stationary or on a bench, verify the following.

- Install through the existing CFW app manager and open the Vehicle Information entry.
- Compare each value and unit to the offline preview. Check the demo label, degree symbol and clipping.
- Rotate, press, return with Back and reopen. Confirm the same values.
- Remove the app and confirm the rest of the menu still works.

Any failure stops release. A replacement candidate needs a fresh hardware record.

## Promotion

Run **Promote tested CIC archive** from the protected default branch with the recorded identifiers, digest, checklist reference and pass confirmation. Leave publication unchecked for a dry run. The job verifies the archive and GitHub provenance. It cannot read or authenticate a private bench record.

For publication, repeat with publish enabled. The environment reviewer must compare the verification summary to the actual record before approval. The workflow creates a new version tag at the tested commit and publishes the ZIP and checksum list unchanged. Existing tags block publication. If upload fails after tagging, inspect the partial release and tag before retrying. If the download check fails, withdraw the release until the exact published bytes have been verified. Never substitute a rebuilt ZIP.
