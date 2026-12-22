---
title: CIC Data Display v0.1 - Plan
type: feat
date: 2026-12-22
topic: cic-data-display
artifact_contract: ce-unified-plan/v1
product_contract_source: ce-brainstorm
execution: code
---

# CIC Data Display v0.1 - Plan

## Goal Capsule

**Objective** — A developer can take a clean checkout through local preview, automated checks and delivery of a tested BMW CIC High plugin.

**Means** — Build cic-data-display as an independent native CIC Plugin Framework app with local Make commands and GitHub Actions.

**Product authority** — The user confirmed the v0.1 scope below. Live vehicle data belongs to v0.2.

**Stop conditions** — Work can start locally. Stop target packaging if SDK or binary checks fail. Stop publication without a matching hardware approval. IDEmu availability never blocks offline work.

## Product Contract

### Summary

Use a read-only display of simulated vehicle readings to prove the development and release workflow. A developer can check the display without a car and identify exactly which package passed hardware testing.

### Key Decisions

- Keep the project beside bmw-cic-mmi (session-settled: user-directed — chosen over adding a third app to the MMI tree to keep the project independently managed).
- Start with simulated readings (session-settled: user-approved — chosen over live integration so the build and validation workflow can be exercised offline).

### Requirements

- R1. A clean checkout on Apple Silicon supports documented setup and prerequisite diagnostics without depending on a sibling checkout.
- R2. The native plugin follows the pinned framework SDK contract for its manifest, entry point and menu lifecycle.
- R3. The screen visibly identifies simulated RPM, coolant temperature in °C and battery voltage in V as demo readings.
- R4. Local preview and offline tests use the same repeatable readings as the packaged demo.
- R5. Local CI and GitHub Actions check every proposed change with offline tests, a QNX SH4 build and package validation.
- R6. Packaging produces a versioned USB ZIP for an existing compatible framework installation, with a SHA-256 manifest and source revision.
- R7. IDEmu evaluation documents setup, firmware prerequisites, plugin loading results and any unsupported checks.
- R8. A GitHub release uses the exact candidate verified on CIC High hardware, with a recorded test result.
- R9. Builds and published artifacts exclude BMW firmware, local credentials and emulator images.

### Key Flows

- F1. **Develop** — Run make setup and make doctor, then use make test, make preview and make build to check a change.
- F2. **Validate** — Run make ci locally and compare its result with GitHub Actions. Use make package and make verify to prepare a candidate.
- F3. **Review** — Use make emulate when supported. Check menu entry, legibility, controller navigation, Back and reopening on the target head unit before release.

### Acceptance Examples

- AE1. **Offline display (R3–R4)** — With no car connected, preview shows three labeled sample readings with units. Reopening restores the same values.
- AE2. **Invalid candidate (R5–R6)** — A wrong-architecture module or missing manifest fails validation. Changing the ZIP after packaging fails checksum verification.
- AE3. **Emulation unavailable (R7–R8)** — If IDEmu boots the BMW menu but cannot load the plugin, record the failed step and mark plugin checks untested. Hardware validation remains required.
- AE4. **Release identity (R8)** — If a rebuilt archive differs from the hardware-tested archive, it needs a new hardware check before publication.

### Scope Boundaries

No vehicle queries, CAN writes, automatic head-unit installation or modifications to bmw-cic-mmi. IDEmu is an optional integration check. A successful local preview alone cannot establish target compatibility.

### Dependencies and research

- The [CIC Plugin Framework](https://github.com/josemalm32/cic-plugin-framework) documents QNX 6.3 SH4 and GCC 3.3.5 tools. The existing MMI development setup uses a pinned ubis Linux ARM64 Docker image with GCC 13.
- [IDEmu](https://github.com/herrbimmer/IDEmu) documents CIC High menu and controller support and requires separately supplied firmware. Its simulated CAN data does not reach the CIC HMI.

## Planning Contract

### Key Technical Decisions

- KTD1. Use a project-owned Makefile and Python 3.13 tooling with a digest-pinned Linux ARM64 container (session-settled: user-approved — chosen over starting with a separate Windows installation to reuse the existing Mac workflow). Pin `ghcr.io/ubis/qnx6-sh4-toolchain@sha256:7f0a7a81aabbf777a7d829a18177228f7a3bbf904709452489b8d0a1579726df` for the first probe.
- KTD2. Use the [official SDK](https://github.com/josemalm32/cic-plugin-framework/blob/main/docs/develop/agent-sdk.md) and its inventory lock (session-settled: user-approved — chosen over tracking upstream main so a framework change cannot silently alter a release). Select a published kit matching the target runtime. Record its revision, archive digest and minimum ABI. Follow the kit's AGENTS.md and [native plugin contract](https://github.com/josemalm32/cic-plugin-framework/blob/main/docs/develop/plugins.md).
- KTD3. Use native C list callbacks and a host preview of the same row strings (session-settled: user-approved — chosen over relying on LVGL preview because BMW controls native layout). Use a local HTML fixture with escaped host output to inspect labels and spacing. Only the HMI can establish font, clipping and controller behavior.
- KTD4. Use [GitHub-hosted Ubuntu ARM64](https://docs.github.com/en/actions/reference/runners/github-hosted-runners) for CI (session-settled: user-approved — chosen over a dedicated Mac runner to match the container architecture). Run the same Make targets locally and remotely.
- KTD5. Promote one immutable candidate after a human hardware check. Rebuilding on a release tag would invalidate the evidence. Use a separate manual publication workflow with a trusted maintainer approval.

### Risks and dependencies

Git is initialized locally on main. Leave all changes unstaged and uncommitted for owner review. The owner will create the first commit, connect their personal GitHub repository and push. Until then, mark local builds as uncommitted test builds and exclude them from release promotion. Hosted checks await the owner’s push and enabled Actions. No public repository creation or device writes are part of setup.

A GCC 13 link can succeed with unresolved target imports. Require SDK validation and actual loading before declaring compatibility. If the alternate toolchain fails, retain diagnostics and test against a separately provisioned official QNX toolchain. Keep target CI blocked until the chosen compiler is available to it. Never bundle proprietary compiler files. A denied Docker socket is a host access failure, separate from compiler failure.

## Implementation Units

### U1. Prove the toolchain against the SDK

**Requirements** R1, R2, F1. **Dependencies** None.

**Files** `Makefile`, `.gitignore`, `.cic-dev/toolchain.lock`, `.cic-dev/setup.py`, `.cic-dev/probe.py`, `sdk.lock.json`, `README.md`.

**Approach**

1. Implement setup and doctor using KTD1–2. Accept a verified local SDK archive or fetch the pinned official asset when available. Keep caches, local paths and output ignored. Report host compiler, Python, Docker server, image architecture and SDK mismatch separately.
2. Generate a disposable minimal native module from the kit. Inspect the SDK's compiler settings and adapt its invocation to the ubis tools without modifying the pinned kit. Mount inputs read-only and use a fresh writable output with networking disabled after setup.
3. Inspect the module for ELF32 little-endian SuperH, shared object type, exported cicfw_module_query, dependencies and undefined symbols against the selected runtime. Preserve the report and pin the working invocation. Reserve load verification for U5 or U6.

**Tests and completion**

- On a clean machine without the sibling tree, repeated setup resolves the same inputs and the probe passes static checks.
- Verify SDK acquisition on a clean ARM64 runner with read-only pull request permissions and no secrets. If only a local archive exists, block U4 until an authorized source can supply the same verified bytes.
- An altered SDK, inaccessible daemon or missing compiler produces a specific failure and no candidate.

### U2. Build the native demo and offline preview

**Requirements** R2–R4, F1. **Dependencies** U1 for target builds. Host tests may proceed while the probe is blocked.

**Files** `plugin.ini`, `src/module.c`, `src/readings.c`, `src/readings.h`, `tests/test_rows.c`, `.cic-dev/preview.py`, `Makefile`.

**Approach** Use KTD3. Register cic-data-display under VehicleInformation with an explicit demo title and the library name `cic_data_display.so`. Render fixed integer readings and tenths of a volt without locale-dependent numeric formatting. Respect the host row count, buffer sizes and SDK character encoding. Leave Back and list navigation to the framework. Build the same formatter into a host test executable and the target library.

**Tests and completion**

- Covers AE1. Compare all three host rows against literal expected values and units, repeat after reopen and generate the preview offline.
- Zero and partial row capacity respect the supplied bounds. Unsupported ABI fails cleanly.
- The target build passes the U1 binary checks using the real plugin and manifest.

### U3. Package and verify a fresh USB candidate

**Requirements** R2, R5, R6, R9, F2. **Dependencies** U1, U2.

**Files** `.cic-dev/package.py`, `tests/test_package.py`, `Makefile`, `docs/install.md`.

**Approach** Follow the SDK check and package rules. Stage only `plugins/cic-data-display/plugin.ini` and `plugins/cic-data-display/cic_data_display.so` at the archive root. Validate the extracted structure, library reference, ABI, ID and version. Produce a versioned ZIP, SHA256SUMS and separate metadata with commit, SDK, compiler and digest. Use run-specific paths and require explicit candidate input for verification. Document installation through an existing CFW app manager and removal of only this app.

**Tests and completion**

- A fresh build verifies offline. Inspect the archive independently of the staging tree.
- Covers AE2. Reject a host binary, absent manifest, mismatched library, duplicate or unexpected entry, unsafe path and altered ZIP.
- After a successful package, force a failed build. The failed run cannot publish the old output.

### U4. Run the local pipeline in GitHub Actions

**Requirements** R1, R5, R6, R9, F2. **Dependencies** U3.

**Files** `.github/workflows/ci.yml`, `Makefile`, `README.md`.

**Approach** Run make setup, doctor and ci on pull requests and pushes using ubuntu-24.04-arm. Make ci runs host tests, generates preview evidence, builds once, packages that build and verifies it. Pin action revisions and use read-only repository permissions. Upload only current-run outputs after success. Only successful protected default-branch pushes qualify for promotion. Record the GitHub run and artifact IDs alongside the source SHA and ZIP digest in the run summary.

**Tests and completion**

- A clean hosted run and a local run pass the same checks without private firmware or emulator dependencies.
- A broken manifest fails CI before upload. Pull request artifacts cannot enter the release workflow.

### U5. Evaluate IDEmu locally

**Requirements** R3, R4, R7, R9, F3. **Dependencies** U3 for app checks. Baseline boot can start earlier.

**Files** `.cic-dev/emulate.py`, `docs/idemu.md`, `Makefile`.

**Approach** Document an Apple Silicon release and its prerequisites. Use the IDEmu assistant with local firmware to create and boot a disposable [CIC High environment](https://github.com/herrbimmer/IDEmu/blob/main/docs/CIC.md). Record emulator and firmware versions. Check CFW storage, menu prerequisites and supported installation access before attempting to load the candidate. Make emulate reports the last verified stage and opens the local validation checklist. Keep images and screenshots outside release outputs.

**Tests and completion**

- Covers AE3. Distinguish missing inputs, baseline boot, CFW menu, plugin load and interaction. Record the first failure and leave downstream checks untested.
- Where supported, compare displayed values with the fixture, inspect °C and clipping, rotate, select, go Back and reopen. Document the result even if only baseline boot works.

### U6. Verify hardware and promote the tested archive

**Requirements** R3, R6, R8, R9, F3. **Dependencies** U4 and a documented U5 outcome. Emulator success is optional.

**Files** `docs/release.md`, `.github/workflows/release.yml`, `.cic-dev/promote.py`, `tests/test_promotion.py`.

**Approach**

1. Retrieve a successful U4 candidate by run and artifact ID. Verify its digest before staging manually. On a stationary CIC High with compatible CFW, record firmware, runtime, menu entry, three readings, units, clipping, Back, reopen and removal. Record tester, result, SHA, version, artifact ID and ZIP digest in the release approval.
2. Require a maintainer to approve that record for manual promotion. Validate the source workflow, branch, event, commit, version and digest against GitHub metadata and the downloaded bytes. Reject an existing conflicting tag or release.
3. Grant release write access only to the publication job. Publish the unchanged ZIP and checksums for the verified commit. Verify the downloaded release digest. If it differs, stop distribution and flag the release for withdrawal.

**Tests and completion**

- Covers AE4. A dry run accepts only matching evidence. Reject expired artifacts, wrong commits, failed checks, absent approval and changed bytes.
- A hardware failure blocks release. A replacement candidate requires a new hardware check.

## Verification Contract

| Environment | Run | Evidence |
|---|---|---|
| Clean Apple Silicon checkout | make setup, make doctor, make probe | Pinned input identities and target ELF report |
| Offline after setup | make test, make preview | Passing host and negative tests plus a local demo preview |
| Mac and hosted ARM64 | make ci | Fresh build, validated archive and source metadata |
| Manual packaging | make package then make verify CANDIDATE=path/to/candidate | Independent archive and checksum check |
| Local IDEmu | make emulate | Stage-by-stage record including untested steps |
| CIC High and release workflow | U6 checklist and promotion dry run | Hardware evidence tied to the exact candidate |

## Definition of Done

- U1–U4 pass their positive and negative checks from an independent checkout. A developer can follow the README without the MMI project.
- U5 records actual emulator coverage or a reproducible limitation. A preview screenshot never substitutes for a hardware result.
- U6 rejects invalid promotion evidence. The release is complete only when the published ZIP matches the hardware-approved digest. Until then, label the archive a test candidate.
