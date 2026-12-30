# Contributing to TEE-IO Device Validation Utility

Thank you for your interest in contributing to the TEE-IO Device Validation Utility (TEE-IO Validator).
This document describes the contribution process, the Developer Certificate of Origin (DCO) that every commit must carry, and the rules for contributions that were created or assisted with AI (artificial intelligence) tools.

## License

TEE-IO Validator is licensed under the terms in [LICENSE](LICENSE.md). By contributing to the project, you agree to the license and copyright terms therein and release your contribution under these terms.

## Commit guidelines

### Commit scope

Write isolated commits for each component/module.

### Commit messages

When you create a commit, please write a clear and concise commit message that describes the change.
A good commit message should explain the "what" and "why" of the change, not just the "how".
This helps other contributors understand the purpose of the change and makes it easier to review and maintain the codebase.
Use a maximum of 80 characters per line. Use a blank line between the commit message title and the body.

### Commit titles

All commit titles should follow the format (all fields are required):

    <type>(<component/module>): <subject>

    body (required)

Where:

- `<type>` is a noun describing the type of change (e.g., `fix`, `feat`, `docs`, `refactor`, etc.),
- `<component/module>` is the name of the component / module affected by the change (e.g., `pcie_ide_test_lib/test_case`), `component` is required, `module` is optional.
  A component is a directory under `teeio-validator/`: a library in `teeio-validator/library/` (e.g., `pcie_ide_lib`, `multi_ide_test_lib`), the `teeio_validator` application or `tools`.
- `<subject>` is a brief description of the change

For example:

```
fix(pcie_ide_lib): skip IDE Control Register without Link IDE support

check_stream_id_used_in_rootport() skipped the IDE Control Register
only inside the Link IDE branch. Without Link IDE support it read the
Selective IDE Stream Register Blocks 4 bytes too early and missed a
stream_id used by an enabled Selective IDE Stream. Skip the IDE
Capability and Control Registers before both branches.
```

This is a common convention used in many open-source projects and helps maintain a consistent commit history. See [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/) for more details and examples.

### Repository-scoped changes

When a change affects the repository as a whole rather than a specific component or module (e.g., changes to CI configuration, build scripts, the `spdm-emu` submodule, documentation at the root level or in `doc/`, or tooling), use `teeio` as the component name. For example:

```
docs(teeio): add commit message and title conventions

Add sections describing the required commit message format,
including the conventional commit title structure and the
mandatory body field. This aligns contribution guidelines with
the project's existing commit history and the Conventional
Commits specification.
```

## Versioning and releases

The repository has one version, which follows
[Semantic Versioning 2.0.0](https://semver.org/spec/v2.0.0.html). It is
defined in `teeio-validator/include/teeio_version.h` by `TEEIO_VERSION_MAJOR`,
`TEEIO_VERSION_MINOR`, `TEEIO_VERSION_PATCH` and `TEEIO_VERSION_RC`.
`teeio_validator`, `lside` and `setide` print it as `X.Y.Z`, or as `X.Y.Z-rc.N`
when `TEEIO_VERSION_RC` is N > 0 (a release candidate). Each release is the tag
`vX.Y.Z` or `vX.Y.Z-rc.N`; a release candidate comes before the final release
of the same `X.Y.Z`.

Choose the next version from the commits since the previous final release:

- `fix` commits only: increase PATCH.
- A `feat` commit: increase MINOR and set PATCH to 0.
- A breaking change, marked with `!` after the component (e.g.
  `feat(tools)!: ...`) or with a `BREAKING CHANGE:` footer: increase MAJOR and
  set MINOR and PATCH to 0. While MAJOR is 0, increase MINOR instead.

To release a version:

1. Open a pull request with one commit that changes only
   `teeio_version.h`, titled `chore(teeio): bump version to X.Y.Z` or
   `chore(teeio): bump version to X.Y.Z-rc.N`. For the first release candidate
   of a version set the new MAJOR, MINOR and PATCH and `TEEIO_VERSION_RC` to 1;
   for the next one increase only `TEEIO_VERSION_RC`. For the final release set
   `TEEIO_VERSION_RC` back to 0.
2. The **Check version change** job of the `Release` workflow
   (`.github/workflows/release.yml`) fails when the version is not above the
   version of `main` and every `v*` tag, or when its tag exists. The
   `Release preview comment` workflow (`.github/workflows/release-comment.yml`)
   keeps one comment on the pull request up to date with the release that the
   merge creates: the tag, the title `TEE-IO Validator <tag>`, whether it is a
   release or a pre-release, and the release notes; or the error. It deletes
   the comment when the pull request no longer changes the version. It also
   comments on pull requests from forks: it runs with the workflow file of
   `main` and never runs code of the pull request. GitHub takes a
   `workflow_run` workflow only from `main`, so it comments only once it is on
   `main`, and a change to it takes effect only after it is merged.
3. Merge the pull request. The `Release` workflow tags the commit that changed
   the version on `main` and publishes the GitHub release
   `TEE-IO Validator <tag>`. A release candidate is a pre-release and never
   becomes the latest release. The notes list the pull requests merged since
   the previous release (for a final release: since the previous final
   release, so they cover all its release candidates) as
   `<title> (#<number>) @<author>`, each once, in the section of its strongest
   commit: breaking changes, features, fixes or other changes. A commit pushed
   to `main` without a pull request is not listed; if a pull request cannot be
   looked up, nothing is released. A release holds only the source archives of
   GitHub, which do not contain the `spdm-emu` submodule.

Do not create `v*` tags or releases by hand. If a version change was not
released, e.g. because the run failed, run the `Release` workflow manually
(**Actions** > **Release** > **Run workflow**) with the commit of `main` that
changed the version. `bash .github/scripts/release_test.sh` tests the release
script; the check job runs it too.

## Sign your work

Please use the sign-off line at the end of the patch. Your signature certifies that you wrote the patch or otherwise have the right to pass it on as an open-source patch. The rules are pretty simple: if you can certify
the below (from [developercertificate.org](http://developercertificate.org/)):

```
Developer Certificate of Origin
Version 1.1

Copyright (C) 2004, 2006 The Linux Foundation and its contributors.
660 York Street, Suite 102,
San Francisco, CA 94110 USA

Everyone is permitted to copy and distribute verbatim copies of this
license document, but changing it is not allowed.

Developer's Certificate of Origin 1.1

By making a contribution to this project, I certify that:

(a) The contribution was created in whole or in part by me and I
    have the right to submit it under the open source license
    indicated in the file; or

(b) The contribution is based upon previous work that, to the best
    of my knowledge, is covered under an appropriate open source
    license and I have the right under that license to submit that
    work with modifications, whether created in whole or in part
    by me, under the same open source license (unless I am
    permitted to submit under a different license), as indicated
    in the file; or

(c) The contribution was provided directly to me by some other
    person who certified (a), (b) or (c) and I have not modified
    it.

(d) I understand and agree that this project and the contribution
    are public and that a record of the contribution (including all
    personal information I submit with it, including my sign-off) is
    maintained indefinitely and may be redistributed consistent with
    this project or the open source license(s) involved.
```

Then you just add a line to every git commit message:

    Signed-off-by: Joe Smith <joe.smith@email.com>

Use your real name (sorry, no pseudonyms or anonymous contributions.)

If you set your `user.name` and `user.email` git configs, you can sign your
commit automatically with `git commit -s`.

## AI assistance

Contributions may be developed with the help of AI coding assistants. When they
are, three rules apply. They follow from the fact that the DCO is a
certification that **only a human** can make. Generative-AI assistance must be
declared with the name and version of the tool used.
This mirrors the [Linux kernel policy on AI coding assistants](https://docs.kernel.org/process/coding-assistants.html).

#### 1. Do NOT attribute AI in `Signed-off-by`

An AI tool **must not** be named in a `Signed-off-by` line, and a contributor
must never sign off on behalf of an AI tool. The `Signed-off-by` line is the DCO
certification described above: it is a legal statement that a human makes and
takes responsibility for. A human contributor remains fully responsible for an
AI-assisted contribution, including:

- reviewing and understanding all AI-generated code;
- confirming it is correct and complies with the project's license; and
- certifying the DCO with their own `Signed-off-by` line.

#### 2. Do NOT attribute AI in `Co-authored-by`

An AI tool **must not** be named in a `Co-authored-by` line. That trailer marks
a co-author of the commit, and authorship of a contribution to this project
rests with the human contributors who are responsible for it, not with the AI
tool that assisted them. Record AI involvement with `Assisted-by` instead (see
below).

#### 3. DO attribute AI in `Assisted-by`

If a commit was generated or assisted by an AI tool, **declare it** with an
`Assisted-by` trailer that includes the tool's name and the model version.
Use the format:

```
Assisted-by: AGENT_NAME:MODEL_VERSION [TOOL1] [TOOL2]
```

- `AGENT_NAME` — the name of the AI tool or agent.
- `MODEL_VERSION` — the specific model and version used.
- `[TOOL1] [TOOL2]` — optional; additional specialized analysis tools.
  Everyday utilities (git, the compiler, make, editors, etc.) should be omitted.

Example commit trailer block:

```
Signed-off-by: Jane Developer <jane.developer@example.com>
Assisted-by: Claude Code:claude-opus-4-8
```

The `Signed-off-by` line is still required and is still the human contributor's
own certification; the `Assisted-by` line is added in addition to it, never
instead of it.

## Code quality checks

Before opening a pull request, ensure that the code builds in both Debug and
Release configurations the same way as CI does, and that your change adds no
new compiler warnings:

```sh
git submodule update --init --recursive
mkdir -p teeio-validator/build && cd teeio-validator/build
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Release -DCRYPTO=mbedtls ..
make -j
```

Repeat with `-DTARGET=Debug` in a clean build directory. Both builds are
enforced in CI and a PR that fails either will not be merged.
