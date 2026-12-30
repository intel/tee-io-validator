#!/usr/bin/env bash
#
# Copyright Notice:
# Copyright 2026 Intel. All rights reserved.
# License: BSD 3-Clause License.
#
# Tests of .github/scripts/release.sh in a scratch repository.
# Usage: bash .github/scripts/release_test.sh

set -euo pipefail

RELEASE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/release.sh"
REPO="$(mktemp -d)"
trap 'rm -rf "$REPO"' EXIT
cd "$REPO"

failures=0
check() {
    if [[ "$2" == "$3" ]]; then
        echo "PASS: $1"
    else
        printf 'FAIL: %s\n  got:      %q\n  expected: %q\n' "$1" "$2" "$3"
        failures=$((failures + 1))
    fi
}
check_contains() {
    if grep -qF -- "$3" <<<"$2"; then
        echo "PASS: $1"
    else
        printf 'FAIL: %s: %q not in\n%s\n' "$1" "$3" "$2"
        failures=$((failures + 1))
    fi
}
check_missing() {
    if grep -qF -- "$3" <<<"$2"; then
        printf 'FAIL: %s: %q in\n%s\n' "$1" "$3" "$2"
        failures=$((failures + 1))
    else
        echo "PASS: $1"
    fi
}

git init -q -b main
git config user.name t
git config user.email t@t
git config commit.gpgsign false
git config tag.gpgsign false
mkdir -p teeio-validator/include

commit() {
    mktemp -p . change.XXXXXX >/dev/null
    git add -A
    git commit -q -m "$1"
    git rev-parse HEAD
}
set_version() {
    mkdir -p teeio-validator/include
    {
        echo "#define TEEIO_VERSION_MAJOR $1"
        echo "#define TEEIO_VERSION_MINOR $2"
        echo "#define TEEIO_VERSION_PATCH $3"
        echo "#define TEEIO_VERSION_RC $4"
        echo '#define TEEIO_VERSION_STRING "x"'
    } >teeio-validator/include/teeio_version.h
}
short() { sed -E 's/^([0-9a-f]{8})[0-9a-f]+ /\1 /'; }
plan() { bash "$RELEASE" plan "$@" 2>/dev/null | short; }
check_pr() { bash "$RELEASE" check "$@" 2>/dev/null | short; }

# Releases before the header were tagged by hand.
root="$(commit "chore(teeio): initial commit")"
git tag v0.3.1 "$root"
old_fix="$(commit "fix(pcie_ide_lib): fix a bug before v0.3.2")"
git tag v0.3.2 "$old_fix"
feat="$(commit "feat(tools): add a feature")"
set_version 0 3 2 0
added="$(commit "refactor(teeio): add the version header")"
fix1="$(commit "fix(pcie_ide_lib): fix a bug")"
breaking="$(commit "refactor(tools)!: change the command line")"

check "no release when the header is added" "$(plan "$root" HEAD)" ""

set_version 0 4 0 1
rc1="$(commit "chore(teeio): bump version to 0.4.0-rc.1")"
fix2="$(commit "fix(pcie_ide_lib): fix another bug")"
set_version 0 4 0 2
rc2="$(commit "chore(teeio): bump version to 0.4.0-rc.2")"
set_version 0 4 0 0
final="$(commit "chore(teeio): bump version to 0.4.0")"

check "rc.1, rc.2 and final in one range, the rcs first" "$(plan "$breaking" HEAD)" \
    "${rc1:0:8} v0.4.0-rc.1
${rc2:0:8} v0.4.0-rc.2
${final:0:8} v0.4.0"
check "one release commit" "$(plan "$rc2" "$final")" "${final:0:8} v0.4.0"

notes="$(bash "$RELEASE" notes "$rc1")"
check_contains "rc.1 notes start at the tag made by hand" "$notes" "Changes since v0.3.2 (${old_fix:0:8}):"
check_contains "rc.1 notes name the version" "$notes" "TEE-IO Validator 0.4.0-rc.1 at ${rc1:0:8}."
check_contains "rc.1 notes list the commit before the header" "$notes" "${feat:0:8}"
check_missing "rc.1 notes skip the fix of v0.3.2" "$notes" "fix a bug before v0.3.2"

notes="$(bash "$RELEASE" notes "$rc2")"
check_contains "rc.2 notes start at rc.1, which is not tagged yet" "$notes" \
    "Changes since v0.4.0-rc.1 (${rc1:0:8}):"
check_contains "without API access a commit is listed with its git author" "$notes" \
    "- fix(pcie_ide_lib): fix another bug (${fix2:0:8}) t"
check_missing "rc.2 notes skip the fix before rc.1" "$notes" "${fix1:0:8}"

git tag v0.4.0-rc.1 "$rc1"
git tag v0.4.0-rc.2 "$rc2"
check_contains "rc.2 notes start at the tag of rc.1" "$(bash "$RELEASE" notes "$rc2")" \
    "Changes since v0.4.0-rc.1 (${rc1:0:8}):"
git checkout -q -b side "$root"
git tag v0.9.0 "$(commit "chore(teeio): unrelated release")"
git checkout -q main

notes="$(bash "$RELEASE" notes "$final")"
check_contains "final notes start at the previous final tag, not at an rc" "$notes" \
    "Changes since v0.3.2 (${old_fix:0:8}):"
check_contains "final notes list the fixes of all rcs" "$notes" "${fix1:0:8}"
check_contains "final notes list the fix after rc.1" "$notes" "${fix2:0:8}"
check_missing "final notes skip the fix of v0.3.2" "$notes" "fix a bug before v0.3.2"
check_contains "breaking change section" "$notes" "### Breaking changes

- refactor(tools)!: change the command line (${breaking:0:8})"
check_contains "feature section" "$notes" "### Features

- feat(tools): add a feature (${feat:0:8})"
check_contains "fix section" "$notes" "### Fixes"
check_contains "other section" "$notes" "### Other changes"
check_missing "a tag that is not reachable does not count" "$notes" "v0.9.0"
git tag -d v0.9.0 >/dev/null

git checkout -q "$final"
check_contains "notes of a ref name the commit" "$(bash "$RELEASE" notes HEAD)" "at ${final:0:8}."
git checkout -q main

# Notes with pull requests, from a stub of the GitHub API. Of each pull request
# GitHub links only one commit, as after a rebase merge.
with_api() (
    # shellcheck source=/dev/null
    source "$RELEASE"
    export GH_TOKEN=token GITHUB_REPOSITORY=owner/repo
    API_RESPONSE="$(mktemp)"
    REQUEST_BODY="$(mktemp)"
    trap 'rm -f "$API_RESPONSE" "$REQUEST_BODY"' EXIT
    # shellcheck disable=SC2329 # called by github_api below
    pr() {
        printf '{"number": %s, "user": {"login": "%s"}, "title": "%s", "merged_at": %s, "base": {"ref": "%s"}}' \
            "$1" "$2" "$3" "$4" "$5"
    }
    # shellcheck disable=SC2329 # called by github_api below
    messages() { jq -n '[$ARGS.positional[] | {commit: {message: .}}]' --args "$@"; }
    # shellcheck disable=SC2329 # called by release.sh
    github_api() {
        echo "$1 $2" >>"$API_LOG"
        [[ -z "${3:-}" ]] || jq -c . "$3" >>"$API_LOG"
        [[ "$1 $2" != "$API_FAIL" ]] || return 1
        case "$2" in
            "commits/$fix1/pulls") echo "[$(pr 12 alice "fix(pcie_ide_lib): fix bugs and the CLI" '"x"' main)]" ;;
            "pulls/12/commits?per_page=100&page=1")
                jq -n '[range(100) | {commit: {message: "docs(teeio): note \(.)"}}]' ;;
            "pulls/12/commits?per_page=100&page=2")
                messages "fix(pcie_ide_lib): fix a bug" $'refactor(tools): change the CLI\n\nBREAKING CHANGE: x' ;;
            "commits/$fix2/pulls")
                echo "[$(pr 20 dave open null main), $(pr 15 carol "fix(pcie_ide_lib): fix another bug" '"x"' fork/a)]" ;;
            "pulls/15/commits?per_page=100&page=1") messages "fix(pcie_ide_lib): fix another bug" ;;
            "commits/$added/pulls") echo "[$(pr 30 erin "Add the version header" '"x"' main)]" ;;
            "pulls/30/commits?per_page=100&page=1")
                messages "refactor(teeio): add the version header" "feat(tools): add a feature" ;;
            commits/*/pulls) echo '[]' ;;
            issues/7/comments*) echo "${COMMENTS:-[]}" ;;
            releases) echo '{"id": 99}' ;;
            issues/* | releases/*) echo '{}' ;;
            *) return 1 ;;
        esac >"$API_RESPONSE"
    }
    "$@" 2>/dev/null
)
API_LOG="$REPO/.git/api.log"
API_FAIL=none
export API_LOG API_FAIL
notes="$(with_api cmd_notes "$final")"
check_contains "a pull request is in the section of its strongest commit, on any page" "$notes" \
    "### Breaking changes

- fix(pcie_ide_lib): fix bugs and the CLI (#12) @alice"
check "a pull request is listed once" "$(grep -c '(#12)' <<<"$notes")" "1"
check_contains "a merged pull request is preferred over an open one" "$notes" \
    "- fix(pcie_ide_lib): fix another bug (#15) @carol"
check_contains "a commit GitHub does not link counts for the section of its pull request" "$notes" \
    "### Features

- Add the version header (#30) @erin"
check "commits without a pull request are left out" "$(grep -cE '^- .* \([0-9a-f]{8}\) t$' <<<"$notes" || true)" "0"
API_FAIL="GET commits/$fix2/pulls"
check "a failed lookup fails the notes" "$(with_api cmd_notes "$final" >/dev/null && echo listed || echo failed)" \
    "failed"
API_FAIL=none

# Publishing: a draft first, then published; never the latest for an rc.
: >"$API_LOG"
check "publish of an rc" "$(with_api cmd_publish "$rc2" v0.4.0-rc.2)" "Released v0.4.0-rc.2 at ${rc2:0:8}"
check "the rc is created as a draft pre-release" \
    "$(grep -A1 '^POST releases$' "$API_LOG" | tail -n 1 | jq -c '[.tag_name, .target_commitish, .name, .prerelease, .draft]')" \
    "[\"v0.4.0-rc.2\",\"$rc2\",\"TEE-IO Validator v0.4.0-rc.2\",true,true]"
check "the rc is published, not as the latest release" \
    "$(grep -A1 '^PATCH releases/99$' "$API_LOG" | tail -n 1 | jq -c .)" '{"draft":false,"make_latest":"false"}'
: >"$API_LOG"
with_api cmd_publish "$final" v0.4.0 >/dev/null
check "a final release is no pre-release" \
    "$(grep -A1 '^POST releases$' "$API_LOG" | tail -n 1 | jq -c '[.name, .prerelease]')" \
    '["TEE-IO Validator v0.4.0",false]'
check "a final release may become the latest" \
    "$(grep -A1 '^PATCH releases/99$' "$API_LOG" | tail -n 1 | jq -r .make_latest)" "legacy"
: >"$API_LOG"
API_FAIL="PATCH releases/99"
check "a failed publish fails" "$(with_api cmd_publish "$final" v0.4.0 || echo failed)" "failed"
check "a failed publish deletes the draft" "$(grep -c '^DELETE releases/99$' "$API_LOG")" "1"
API_FAIL=none
check "publish fails for a tag of another version" \
    "$(with_api cmd_publish "$final" v0.4.1 || echo failed)" "failed"

# The release preview comment of pull request 7.
comment_file="$REPO/.git/comment.md"
printf 'preview\n' >"$comment_file"
: >"$API_LOG"
# shellcheck disable=SC2089,SC2090 # JSON for the stub, not shell words
COMMENTS='[{"id": 5, "user": {"type": "User"}, "body": "<!-- teeio-release-preview --> by hand"}]'
# shellcheck disable=SC2090
export COMMENTS
check "a comment is added" "$(with_api cmd_comment 7 "$comment_file")" "Added the release preview comment"
check "the comment starts with the marker" "$(grep -A1 '^POST issues/7/comments$' "$API_LOG" | tail -n 1)" \
    '{"body":"<!-- teeio-release-preview -->\npreview\n"}'
COMMENTS='[{"id": 6, "user": {"type": "Bot"}, "body": "<!-- teeio-release-preview -->\nold"}]'
check "the comment of the bot is updated" "$(with_api cmd_comment 7 "$comment_file")" \
    "Updated the release preview comment"
: >"$comment_file"
: >"$API_LOG"
check "an empty preview deletes the comment" "$(with_api cmd_comment 7 "$comment_file")" \
    "Deleted the release preview comment"
check "it deletes the comment of the bot" "$(grep '^DELETE' "$API_LOG")" "DELETE issues/comments/6"
COMMENTS='[]'
check "an empty preview without a comment does nothing" "$(with_api cmd_comment 7 "$comment_file")" ""
check "a pull request number must be a number" \
    "$(with_api cmd_comment '7/../../x' "$comment_file" || echo failed)" "failed"

git tag v0.4.0 "$final"
check "a release tagged at its commit is skipped" "$(plan "$rc2" "$final")" ""
git tag -f v0.4.0-rc.2 "$rc1" >/dev/null
check "a tag at another commit fails" "$(plan "$rc1" "$rc2" || echo failed)" "failed"
git tag -f v0.4.0-rc.2 "$rc2" >/dev/null

set_version 0 3 9 0
commit "chore(teeio): set version to 0.3.9" >/dev/null
check "a lower version fails" "$(plan "$final" HEAD || echo failed)" "failed"
set_version 0 4 0 3
commit "chore(teeio): set version to 0.4.0-rc.3" >/dev/null
check "an rc after its final release fails" "$(plan "$final" HEAD^ || echo failed)" "failed"
git reset -q --hard "$final"

# A pull request that adds the header, as when versioning started.
git checkout -q -b add-header "$feat"
set_version 0 3 2 0
commit "refactor(teeio): add the version header" >/dev/null
git checkout -q -b old-main "$feat"
check "a pull request that adds the header changes no version" "$(check_pr old-main add-header || echo failed)" ""
git checkout -q main

git checkout -q -b topic
set_version 0 4 1 0
commit "chore(teeio): bump version to 0.4.1" >/dev/null
git checkout -q main
main_fix="$(commit "fix(tools): fix on main")"
topic="$(git rev-parse topic)"
check "a pull request that changes the version" "$(check_pr main topic)" "${topic:0:8} v0.4.1"
preview="$(bash "$RELEASE" preview main topic)"
check_contains "preview of a final release" "$preview" "### Release preview: TEE-IO Validator v0.4.1"
check_contains "it is a release" "$preview" "publishes it as a release."
check "preview starts with the marker" "$(head -n 1 <<<"$preview")" "<!-- teeio-release-preview -->"
check_contains "preview notes" "$preview" "TEE-IO Validator 0.4.1 at ${topic:0:8}."
git merge -q --no-ff -m "Merge topic" topic
merge="$(git rev-parse HEAD)"
check "a stale branch merged with a merge commit releases the merge" "$(plan "$main_fix" HEAD)" \
    "${merge:0:8} v0.4.1"
check_contains "its notes list the fix merged to main before" "$(bash "$RELEASE" notes "$merge")" \
    "${main_fix:0:8}"

git tag v0.4.1 "$merge"
git checkout -q -b stale "$final"
check "a pull request that does not change the version" "$(check_pr main stale)" ""
check "no preview without a version change" "$(bash "$RELEASE" preview main stale)" ""
set_version 0 4 1 0
commit "chore(teeio): bump version to 0.4.1" >/dev/null
check "a pull request with a version that is not above main fails" \
    "$(check_pr main stale || echo failed)" "failed"
preview="$(bash "$RELEASE" preview main stale 2>/dev/null || echo failed)"
check_contains "preview of an invalid version change" "$preview" "### Release preview: invalid version change"
check_contains "it names the error" "$preview" "not above v0.4.1 of the base branch"
check_contains "it fails" "$preview" "failed"
set_version 0 4 2 1
commit "chore(teeio): bump version to 0.4.2-rc.1" >/dev/null
check "a stale pull request with a version above main" "$(check_pr main stale | cut -d' ' -f2)" "v0.4.2-rc.1"
preview="$(bash "$RELEASE" preview main stale)"
check_contains "preview of a release candidate" "$preview" "### Release preview: TEE-IO Validator v0.4.2-rc.1"
check_contains "it is a pre-release" "$preview" "publishes it as a pre-release, which does not become the latest"
git tag v0.4.2-rc.1 "$final"
check "a pull request whose tag exists fails" "$(check_pr main stale || echo failed)" "failed"
git tag -d v0.4.2-rc.1 >/dev/null
git tag v0.5.0 "$root"
check "a pull request with a version not above a tag made by hand fails" \
    "$(check_pr main stale || echo failed)" "failed"
check_contains "it names the tag" "$(bash "$RELEASE" preview main stale 2>/dev/null || true)" \
    "not above the tag v0.5.0"
git tag -d v0.5.0 >/dev/null
sed -i '/TEEIO_VERSION_RC/d' teeio-validator/include/teeio_version.h
commit "chore(teeio): break the version header" >/dev/null
check "a header without RC fails" "$(check_pr main stale || echo failed)" "failed"
check_contains "its preview names the error" "$(bash "$RELEASE" preview main stale 2>/dev/null || true)" \
    "has no numeric TEEIO_VERSION_RC"
git checkout -q main

check "a commit that does not change the version" "$(plan "$final^" "$final^")" ""
check "an unknown base fails" "$(plan nonexistent HEAD || echo failed)" "failed"

if ((failures > 0)); then
    echo "$failures release test(s) failed"
    exit 1
fi
echo "release tests passed"
