#!/usr/bin/env bash
#
# Copyright Notice:
# Copyright 2026 Intel. All rights reserved.
# License: BSD 3-Clause License.
#
# Tag and release TEE-IO Validator versions; used by .github/workflows/release.yml
# and .github/workflows/release-comment.yml.
#
# A release commit is a commit on the first-parent chain of main whose
# teeio-validator/include/teeio_version.h has another version than its first
# parent: the version commit itself after a squash or rebase merge, the merge
# commit after a merge, so the tag always holds everything main had. The commit
# that adds the header is not one: it kept the version of an earlier release.
# TEEIO_VERSION_RC N > 0 gives the tag v<MAJOR.MINOR.PATCH>-rc.N and a
# pre-release, 0 the tag v<MAJOR.MINOR.PATCH>.
#
# The notes start at the previous release: the highest v* tag reachable from
# the release commit, or the highest release commit before it, so releases
# tagged by hand count too.
#
# Usage:
#   release.sh plan <base> <head>   print "<sha> <tag>" for each release commit
#                                   in <base>..<head>, oldest first; fail when a
#                                   version goes backwards or its tag is taken
#   release.sh check <base> <head>  for a pull request from <head> into <base>:
#                                   print "<head sha> <tag>" when merging it
#                                   changes the version; fail when the version
#                                   is not above the one of <base> and every
#                                   v* tag, or its tag is taken
#   release.sh preview <base> <head>
#                                   print the pull request comment with the
#                                   release that merging <head> makes and its
#                                   notes; "" when it changes no version; the
#                                   error and status 1 when check fails
#   release.sh notes <sha>          print the release notes of a release commit
#   release.sh publish <sha> <tag>  create the tag and GitHub release
#   release.sh comment <pr> <file>  create or update the preview comment of
#                                   pull request <pr> with <file>; delete it
#                                   when <file> is empty
#
# notes, preview, publish and comment use the GitHub REST API, through curl and
# jq, when GH_TOKEN and GITHUB_REPOSITORY are set (GITHUB_API_URL optional).
# notes and preview need pull-requests: read, publish also contents: write,
# comment pull-requests: write.

set -euo pipefail
# A failed command substitution, e.g. of an API call, fails the caller too.
shopt -s inherit_errexit

HEADER="teeio-validator/include/teeio_version.h"
API="${GITHUB_API_URL:-https://api.github.com}"
PRODUCT="TEE-IO Validator"

die() {
    echo "::error::$*" >&2
    exit 1
}

# "MAJOR MINOR PATCH RC" of the header at a commit; "" without the header.
# Fails when the header lacks one of the four lines.
version_at() {
    local text part value major="" minor="" patch="" rc=""
    text="$(git show "$1:$HEADER" 2>/dev/null)" || return 0
    for part in MAJOR MINOR PATCH RC; do
        value="$(sed -nE "s/^#define[[:space:]]+TEEIO_VERSION_${part}[[:space:]]+([0-9]+)[[:space:]]*$/\1/p" \
            <<<"$text" | head -n 1)"
        [[ -n "$value" ]] || die "$HEADER at $1 has no numeric TEEIO_VERSION_$part"
        value=$((10#$value))
        case "$part" in
            MAJOR) major=$value ;;
            MINOR) minor=$value ;;
            PATCH) patch=$value ;;
            RC) rc=$value ;;
        esac
    done
    echo "$major $minor $patch $rc"
}

# v<MAJOR.MINOR.PATCH>[-rc.N] of "MAJOR MINOR PATCH RC".
version_tag() {
    local major minor patch rc
    read -r major minor patch rc <<<"$1"
    if ((rc > 0)); then
        echo "v$major.$minor.$patch-rc.$rc"
    else
        echo "v$major.$minor.$patch"
    fi
}

# "MAJOR MINOR PATCH RC" of a tag v<MAJOR.MINOR.PATCH>[-rc.N]; "" for another
# name.
tag_version() {
    [[ "$1" =~ ^v([0-9]+)\.([0-9]+)\.([0-9]+)(-rc\.([1-9][0-9]*))?$ ]] || return 0
    echo "$((10#${BASH_REMATCH[1]})) $((10#${BASH_REMATCH[2]})) $((10#${BASH_REMATCH[3]})) $((10#${BASH_REMATCH[5]:-0}))"
}

# SemVer order of two "MAJOR MINOR PATCH RC": prints -1, 0 or 1. A release
# candidate comes before the final release of the same MAJOR.MINOR.PATCH.
version_cmp() {
    local -a a b
    read -r -a a <<<"$1"
    read -r -a b <<<"$2"
    ((a[3] == 0)) && a[3]=1000000000
    ((b[3] == 0)) && b[3]=1000000000
    local i
    for i in 0 1 2 3; do
        if ((a[i] < b[i])); then echo -1; return; fi
        if ((a[i] > b[i])); then echo 1; return; fi
    done
    echo 0
}

# Release commits among the commits of git rev-list "$@", as
# "<sha> <version>|<parent version>".
release_commits() {
    local sha version parent
    for sha in $(git rev-list --first-parent "$@" -- "$HEADER"); do
        version="$(version_at "$sha")"
        parent="$(version_at "$sha^")"
        [[ -n "$version" && -n "$parent" && "$version" != "$parent" ]] || continue
        echo "$sha $version|$parent"
    done
}

# Version of the highest v* tag of the repository; "" without one.
highest_tag_version() {
    local tag version highest=""
    while IFS= read -r tag; do
        version="$(tag_version "$tag")"
        [[ -n "$version" ]] || continue
        if [[ -z "$highest" || "$(version_cmp "$version" "$highest")" == 1 ]]; then
            highest="$version"
        fi
    done < <(git tag -l 'v*')
    echo "$highest"
}

cmd_plan() {
    local base="$1" head="$2" releases sha versions version parent tag tagged
    git rev-parse -q --verify "$base^{commit}" >/dev/null || die "unknown commit $base"
    git rev-parse -q --verify "$head^{commit}" >/dev/null || die "unknown commit $head"
    releases="$(release_commits --reverse "$base..$head")"
    while read -r sha versions; do
        [[ -n "$sha" ]] || continue
        version="${versions%|*}"
        parent="${versions#*|}"
        tag="$(version_tag "$version")"
        if [[ "$(version_cmp "$version" "$parent")" != 1 ]]; then
            die "${sha:0:8} changes the version from $(version_tag "$parent") to $tag; a release must increase it"
        fi
        if tagged="$(git rev-parse -q --verify "refs/tags/$tag^{commit}")"; then
            if [[ "$tagged" == "$sha" ]]; then
                echo "$tag is already released at ${sha:0:8}" >&2
                continue
            fi
            die "$tag already exists at ${tagged:0:8}; ${sha:0:8} needs another version"
        fi
        echo "$sha $tag"
    done <<<"$releases"
}

# Fails unless the tag of version is free and version is above base_version
# and above every v* tag, also the ones made by hand.
check_new_version() {
    local version="$1" base_version="$2" tag tagged highest
    tag="$(version_tag "$version")"
    if [[ -n "$base_version" && "$(version_cmp "$version" "$base_version")" != 1 ]]; then
        die "the version changes to $tag, which is not above $(version_tag "$base_version") of the base branch"
    fi
    if tagged="$(git rev-parse -q --verify "refs/tags/$tag^{commit}")"; then
        die "$tag already exists at ${tagged:0:8}; choose another version"
    fi
    highest="$(highest_tag_version)"
    if [[ -n "$highest" && "$(version_cmp "$version" "$highest")" != 1 ]]; then
        die "the version changes to $tag, which is not above the tag $(version_tag "$highest")"
    fi
}

cmd_check() {
    local base head fork version fork_version base_version
    base="$(git rev-parse -q --verify "$1^{commit}")" || die "unknown commit $1"
    head="$(git rev-parse -q --verify "$2^{commit}")" || die "unknown commit $2"
    fork="$(git merge-base "$base" "$head")" || die "${base:0:8} and ${head:0:8} have no common history"
    version="$(version_at "$head")"
    fork_version="$(version_at "$fork")"
    base_version="$(version_at "$base")"
    # Adding the header is no release, as in cmd_plan.
    [[ -n "$version" && -n "$fork_version" && "$version" != "$fork_version" ]] || return 0
    check_new_version "$version" "$base_version"
    echo "$head $(version_tag "$version")"
}

PREVIEW_MARKER="<!-- teeio-release-preview -->"

release_title() {
    echo "$PRODUCT $1"
}

# Runs "$@" in a subshell with errexit into files <out> and <err>, and sets
# RUN_STATUS. Bash ignores errexit in the command of `if ! x="$(cmd)"`, so a
# failure deep in cmd would go unnoticed there.
run_captured() {
    local out="$1" err="$2"
    shift 2
    set +e
    (
        set -e
        "$@"
    ) >"$out" 2>"$err"
    RUN_STATUS=$?
    set -e
}

cmd_preview() {
    local out err planned sha tag kind title=""
    out="$(mktemp)"
    err="$(mktemp)"
    run_captured "$out" "$err" cmd_check "$1" "$2"
    if ((RUN_STATUS == 0)); then
        planned="$(cat "$out")"
        if [[ -z "$planned" ]]; then
            rm -f "$out" "$err"
            return 0
        fi
        read -r sha tag <<<"$planned"
        run_captured "$out" "$err" cmd_notes "$sha"
        ((RUN_STATUS == 0)) || title="cannot build the release notes"
    else
        title="invalid version change"
    fi
    if [[ -n "$title" ]]; then
        sed 's/^::error:://' "$err" >"$out"
        sed 's/^/::error::/' "$out" >&2
        echo "$PREVIEW_MARKER"
        echo "### Release preview: $title"
        echo
        cat "$out"
        rm -f "$out" "$err"
        return 1
    fi
    kind="release"
    [[ "$tag" != *-rc.* ]] || kind="pre-release, which does not become the latest release"
    echo "$PREVIEW_MARKER"
    echo "### Release preview: $(release_title "$tag")"
    echo
    echo "When this pull request is merged, the Release workflow tags the commit"
    echo "that changes the version on \`main\` \`$tag\` and publishes it as a $kind."
    echo "The notes below are built from the head of the pull request (${sha:0:8});"
    echo "the release lists the pull requests as they land on \`main\`."
    echo
    echo "<details open><summary>Release notes</summary>"
    echo
    cat "$out"
    echo
    echo "</details>"
    rm -f "$out" "$err"
}

# "<commit> <tag>" of the release before release commit sha with version
# current; for a final release the final release before it, so that its notes
# list the changes of all its release candidates. It is the highest v* tag
# reachable from the parent of sha, or the highest release commit on its
# first-parent chain, which may not be tagged yet (e.g. an earlier release of
# the same run). "" for none.
previous_release() {
    local sha="$1" final="$2" current="$3" tag commit version versions candidate
    local best="" best_version=""
    git rev-parse -q --verify "$sha^" >/dev/null || return 0
    # "<version>|<commit>|<name>", tags first so that they win a tie.
    local -a candidates=()
    while IFS= read -r tag; do
        version="$(tag_version "$tag")"
        [[ -n "$version" ]] || continue
        candidates+=("$version|$(git rev-parse "$tag^{commit}")|$tag")
    done < <(git tag -l --merged "$sha^" 'v*')
    local releases
    releases="$(release_commits "$sha^")"
    while read -r commit versions; do
        [[ -n "$commit" ]] || continue
        version="${versions%|*}"
        candidates+=("$version|$commit|$(version_tag "$version")")
    done <<<"$releases"
    for candidate in "${candidates[@]}"; do
        version="${candidate%%|*}"
        [[ "$final" != 1 || "${version##* }" == 0 ]] || continue
        [[ "$(version_cmp "$version" "$current")" == -1 ]] || continue
        if [[ -z "$best" || "$(version_cmp "$version" "$best_version")" == 1 ]]; then
            best="$candidate"
            best_version="$version"
        fi
    done
    [[ -n "$best" ]] || return 0
    candidate="${best#*|}"
    echo "${candidate%%|*} ${candidate#*|}"
}

# Section of a commit message: 0 breaking change, 1 feat, 2 fix, 3 other.
message_rank() {
    local subject="${1%%$'\n'*}" type="" breaking=0
    if [[ "$subject" =~ ^([a-z]+)(\([^\)]*\))?(!)?:\  ]]; then
        type="${BASH_REMATCH[1]}"
        [[ -z "${BASH_REMATCH[3]}" ]] || breaking=1
    fi
    if grep -qE '^BREAKING[ -]CHANGE:' <<<"$1"; then
        breaking=1
    fi
    if ((breaking)); then
        echo 0
    elif [[ "$type" == feat ]]; then
        echo 1
    elif [[ "$type" == fix ]]; then
        echo 2
    else
        echo 3
    fi
}

github_enabled() {
    [[ -n "${GH_TOKEN:-}" && -n "${GITHUB_REPOSITORY:-}" ]]
}

# "<number><TAB><login><TAB><title>" of the pull request that brought a commit
# in: a merged one first, then one into main, then the oldest; "" without one.
# A failed lookup fails, so that no release misses a pull request.
commit_pr() {
    github_api GET "commits/$1/pulls" || die "cannot look up the pull request of ${1:0:8}"
    jq -r '[.[] | {number, login: .user.login, title,
                   order: [(if .merged_at then 0 else 1 end),
                           (if .base.ref == "main" then 0 else 1 end), .number]}]
           | sort_by(.order) | first // empty
           | "\(.number)\t\(.login)\t\(.title)"' "$API_RESPONSE"
}

# Section of pull request number: the one of its strongest commit. The commits
# of the pull request count, not only the ones GitHub links to it: after a
# rebase merge it links only the last one.
pr_rank() {
    local page=1 count rank=3 message r
    while :; do
        github_api GET "pulls/$1/commits?per_page=100&page=$page" ||
            die "cannot list the commits of #$1"
        count="$(jq length "$API_RESPONSE")"
        while IFS= read -r -d '' message; do
            r="$(message_rank "$message")"
            ((r >= rank)) || rank=$r
        done < <(jq -j '.[] | .commit.message + "\u0000"' "$API_RESPONSE")
        ((count == 100)) || break
        page=$((page + 1))
    done
    echo "$rank"
}

# Lists each pull request with a commit in the release once, as
# "- <title> (#<number>) @<author>", in the section of its strongest commit. A
# commit without a pull request is left out. Without API access (a local run)
# it lists the commits instead, as "- <subject> (<sha8>) <author>".
cmd_notes() {
    local sha version tag final=1 previous base="" base_tag="" range commit info number login title key
    local -a commits=() entries=()
    local -A entry_rank=() entry_line=()
    sha="$(git rev-parse -q --verify "$1^{commit}")" || die "unknown commit $1"
    version="$(version_at "$sha")"
    [[ -n "$version" ]] || die "${sha:0:8} has no $HEADER"
    tag="$(version_tag "$version")"
    [[ "${version##* }" == 0 ]] || final=0
    previous="$(previous_release "$sha" "$final" "$version")"
    [[ -z "$previous" ]] || read -r base base_tag <<<"$previous"
    range="$sha"
    [[ -z "$base" ]] || range="$base..$sha"

    mapfile -t commits < <(git rev-list --reverse --no-merges "$range")
    for commit in "${commits[@]}"; do
        if ! github_enabled; then
            key="c$commit"
            entries+=("$key")
            entry_rank[$key]="$(message_rank "$(git log -1 --format=%B "$commit")")"
            entry_line[$key]="- $(git log -1 --format='%s (%h) %an' --abbrev=8 "$commit")"
            continue
        fi
        info="$(commit_pr "$commit")" || exit 1
        [[ -n "$info" ]] || continue
        IFS=$'\t' read -r number login title <<<"$info"
        key="pr$number"
        [[ -z "${entry_rank[$key]:-}" ]] || continue
        entries+=("$key")
        entry_rank[$key]="$(pr_rank "$number")" || exit 1
        entry_line[$key]="- $title (#$number) @$login"
    done

    echo "$PRODUCT ${tag#v} at ${sha:0:8}. \`teeio_validator\`, \`lside\` and"
    echo "\`setide\` print version \`${tag#v}\`."
    echo
    if [[ -n "$base" ]]; then
        echo "Changes since $base_tag (${base:0:8}):"
    else
        echo "Changes:"
    fi
    local section
    for section in 0 1 2 3; do
        local -a items=()
        for key in "${entries[@]}"; do
            [[ "${entry_rank[$key]}" != "$section" ]] || items+=("${entry_line[$key]}")
        done
        ((${#items[@]} > 0)) || continue
        echo
        case "$section" in
            0) echo "### Breaking changes" ;;
            1) echo "### Features" ;;
            2) echo "### Fixes" ;;
            *) echo "### Other changes" ;;
        esac
        echo
        printf '%s\n' "${items[@]}"
    done
    echo
    echo "The source archives do not contain the \`spdm-emu\` submodule: clone the"
    echo "tag with \`--recursive\` and build it as \`doc/teeio_validator_build.md\`"
    echo "describes."
}

# Creates the release as a draft and then publishes it, which creates the tag
# at the release commit; if publishing fails, it deletes the draft. A release
# candidate becomes a pre-release, which is never the latest release.
cmd_publish() {
    local sha tag="$2" prerelease=false latest=legacy version notes id
    github_enabled || die "GH_TOKEN or GITHUB_REPOSITORY is not set"
    sha="$(git rev-parse -q --verify "$1^{commit}")" || die "unknown commit $1"
    version="$(version_at "$sha")"
    [[ -n "$version" && "$(version_tag "$version")" == "$tag" ]] ||
        die "the version of ${sha:0:8} is not $tag"
    if [[ "$tag" == *-rc.* ]]; then
        prerelease=true
        latest=false
    fi
    notes="$(cmd_notes "$sha")"
    jq -n --arg tag "$tag" --arg sha "$sha" --arg name "$(release_title "$tag")" \
        --arg body "$notes" --argjson prerelease "$prerelease" \
        '{tag_name: $tag, target_commitish: $sha, name: $name, body: $body,
          prerelease: $prerelease, draft: true}' >"$REQUEST_BODY"
    github_api POST releases "$REQUEST_BODY" || die "creating the $tag release failed"
    id="$(jq -r .id "$API_RESPONSE")"
    jq -n --arg latest "$latest" '{draft: false, make_latest: $latest}' >"$REQUEST_BODY"
    if ! github_api PATCH "releases/$id" "$REQUEST_BODY"; then
        github_api DELETE "releases/$id" || true
        die "publishing the $tag release failed; deleted the draft"
    fi
    echo "Released $tag at ${sha:0:8}"
}

# Calls the GitHub REST API of the repository; the response is in
# $API_RESPONSE. Fails, after printing the response, unless the status is 2xx.
github_api() {
    local method="$1" path="$2" data="${3:-}" status
    status="$(curl -sS -X "$method" \
        -H "Authorization: Bearer $GH_TOKEN" \
        -H "Accept: application/vnd.github+json" \
        ${data:+-H "Content-Type: application/json" --data-binary "@$data"} \
        -o "$API_RESPONSE" -w '%{http_code}' \
        "$API/repos/$GITHUB_REPOSITORY/$path")" || status=000
    if [[ "$status" != 2* ]]; then
        cat "$API_RESPONSE" >&2
        echo "$method $path: HTTP $status" >&2
        return 1
    fi
}

# The comment always starts with PREVIEW_MARKER, by which the next run finds it
# among the comments of bots.
cmd_comment() {
    local pr="$1" file="$2" page=1 id="" count
    [[ "$pr" =~ ^[1-9][0-9]{0,9}$ ]] || die "invalid pull request number '$pr'"
    github_enabled || die "GH_TOKEN or GITHUB_REPOSITORY is not set"
    while :; do
        github_api GET "issues/$pr/comments?per_page=100&page=$page" ||
            die "cannot list the comments of #$pr"
        id="$(jq -r --arg marker "$PREVIEW_MARKER" \
            '[.[] | select(.user.type == "Bot" and (.body | startswith($marker)))][0].id // empty' \
            "$API_RESPONSE")"
        count="$(jq length "$API_RESPONSE")"
        [[ -z "$id" && "$count" -eq 100 ]] || break
        page=$((page + 1))
    done
    if [[ ! -s "$file" ]]; then
        if [[ -n "$id" ]]; then
            github_api DELETE "issues/comments/$id" || die "cannot delete comment $id"
            echo "Deleted the release preview comment"
        fi
        return 0
    fi
    jq -n --rawfile body "$file" --arg marker "$PREVIEW_MARKER" \
        '{body: (if ($body | startswith($marker)) then $body else $marker + "\n" + $body end)}' \
        >"$REQUEST_BODY"
    if [[ -n "$id" ]]; then
        github_api PATCH "issues/comments/$id" "$REQUEST_BODY" || die "cannot update comment $id"
        echo "Updated the release preview comment"
    else
        github_api POST "issues/$pr/comments" "$REQUEST_BODY" || die "cannot comment on #$pr"
        echo "Added the release preview comment"
    fi
}

# release_test.sh sources this script to call the functions with a stub API.
[[ "${BASH_SOURCE[0]}" == "$0" ]] || return 0

API_RESPONSE="$(mktemp)"
REQUEST_BODY="$(mktemp)"
trap 'rm -f "$API_RESPONSE" "$REQUEST_BODY"' EXIT

case "${1:-}" in
    plan) [[ $# -eq 3 ]] || die "usage: $0 plan <base> <head>"; cmd_plan "$2" "$3" ;;
    check) [[ $# -eq 3 ]] || die "usage: $0 check <base> <head>"; cmd_check "$2" "$3" ;;
    preview) [[ $# -eq 3 ]] || die "usage: $0 preview <base> <head>"; cmd_preview "$2" "$3" ;;
    notes) [[ $# -eq 2 ]] || die "usage: $0 notes <sha>"; cmd_notes "$2" ;;
    publish) [[ $# -eq 3 ]] || die "usage: $0 publish <sha> <tag>"; cmd_publish "$2" "$3" ;;
    comment) [[ $# -eq 3 ]] || die "usage: $0 comment <pr> <file>"; cmd_comment "$2" "$3" ;;
    *) die "usage: $0 plan|check|preview <base> <head> | notes <sha> | publish <sha> <tag> | comment <pr> <file>" ;;
esac
