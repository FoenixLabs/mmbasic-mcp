#!/usr/bin/env bash
set -euo pipefail

usage() {
  cat <<'EOF'
Usage: scripts/release.sh <version> [options]

Create and push an annotated version tag (vX.Y.Z) from the master branch.
Pushing the tag triggers the GitHub Actions workflow that builds mcp-gen1 and
mcp-gen2 and publishes the versioned GitHub Release.

Arguments:
  <version>              Version number, with or without leading 'v'
                         (e.g., 1.0.0, v1.0.0, 1.0.0-rc1).

Options:
  -m, --message <text>   Custom annotated tag message (default: "Release <tag>")
  -r, --remote <name>    Git remote to validate and push to (default: origin)
  -y, --yes              Skip interactive confirmation prompt
  -n, --dry-run          Validate everything and print planned actions without
                         creating or pushing a tag
  -h, --help             Show this help message
EOF
}

VERSION=""
MESSAGE=""
REMOTE="origin"
ASSUME_YES=0
DRY_RUN=0

while [ "$#" -gt 0 ]; do
  case "$1" in
    -m|--message)
      [ "$#" -ge 2 ] || { echo "Error: $1 requires an argument" >&2; exit 2; }
      MESSAGE="$2"
      shift 2
      ;;
    -r|--remote)
      [ "$#" -ge 2 ] || { echo "Error: $1 requires an argument" >&2; exit 2; }
      REMOTE="$2"
      shift 2
      ;;
    -y|--yes)
      ASSUME_YES=1
      shift
      ;;
    -n|--dry-run)
      DRY_RUN=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    -*)
      echo "Error: unknown option: $1" >&2
      usage >&2
      exit 2
      ;;
    *)
      if [ -n "$VERSION" ]; then
        echo "Error: unexpected extra argument: $1" >&2
        usage >&2
        exit 2
      fi
      VERSION="$1"
      shift
      ;;
  esac
done

if [ -z "$VERSION" ]; then
  echo "Error: version argument is required" >&2
  usage >&2
  exit 2
fi

# Normalize to leading 'v' and validate semantic version format.
TAG="${VERSION#v}"
TAG="v${TAG}"
if ! [[ "$TAG" =~ ^v[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.-]+)?$ ]]; then
  echo "Error: invalid version '${VERSION}'. Expected format like 1.0.0, v1.0.0, or v1.0.0-rc1." >&2
  exit 2
fi

if [ -z "$MESSAGE" ]; then
  MESSAGE="Release ${TAG}"
fi

REPO_ROOT="$(git rev-parse --show-toplevel 2>/dev/null || true)"
if [ -z "$REPO_ROOT" ]; then
  echo "Error: must be run inside a git repository." >&2
  exit 1
fi
cd "$REPO_ROOT"

# Ensure we are on master.
BRANCH="$(git symbolic-ref --quiet --short HEAD || true)"
if [ "$BRANCH" != "master" ]; then
  echo "Error: releases must be created from the 'master' branch (current: '${BRANCH:-detached HEAD}')." >&2
  exit 1
fi

# Ensure working tree and index have no uncommitted changes.
if ! git diff --quiet || ! git diff --cached --quiet; then
  echo "Error: working tree has uncommitted changes. Commit or stash them first." >&2
  exit 1
fi
if [ -n "$(git ls-files --others --exclude-standard)" ]; then
  echo "Error: working tree has untracked files. Clean or commit them first." >&2
  git status --short >&2
  exit 1
fi

# Ensure remote exists and fetch latest master and tags.
REMOTE_URL="$(git remote get-url "$REMOTE" 2>/dev/null || true)"
if [ -z "$REMOTE_URL" ]; then
  echo "Error: git remote '${REMOTE}' does not exist." >&2
  exit 1
fi

echo "Fetching '${REMOTE}/master' and version tags..."
git fetch "$REMOTE" master "refs/tags/v*:refs/tags/v*"

LOCAL_SHA="$(git rev-parse HEAD)"
REMOTE_SHA="$(git rev-parse "${REMOTE}/master")"
if [ "$LOCAL_SHA" != "$REMOTE_SHA" ]; then
  echo "Error: local 'master' (${LOCAL_SHA:0:7}) does not match '${REMOTE}/master' (${REMOTE_SHA:0:7})." >&2
  echo "Pull or push your commits on 'master' before tagging a release." >&2
  exit 1
fi

# Ensure tag does not already exist locally or on remote.
if git rev-parse -q --verify "refs/tags/${TAG}" >/dev/null; then
  echo "Error: tag '${TAG}' already exists locally." >&2
  exit 1
fi
if git ls-remote --exit-code --tags "$REMOTE" "refs/tags/${TAG}" >/dev/null 2>&1; then
  echo "Error: tag '${TAG}' already exists on remote '${REMOTE}'." >&2
  exit 1
fi

PREV_TAG="$(git tag --list 'v*' --sort=-version:refname | head -n 1 || true)"
SHORT_SHA="$(git rev-parse --short=7 "$LOCAL_SHA")"
COMMIT_SUBJECT="$(git show -s --format=%s "$LOCAL_SHA")"

echo ""
echo "Release Summary"
echo "---------------"
echo "  Tag:         ${TAG}"
if [[ "$TAG" == *-* ]]; then
  echo "  Type:        Pre-release"
else
  echo "  Type:        Release (Latest)"
fi
echo "  Branch:      master"
echo "  Commit:      ${SHORT_SHA} (${COMMIT_SUBJECT})"
echo "  Remote:      ${REMOTE} (${REMOTE_URL})"
echo "  Tag message: ${MESSAGE}"
if [ -n "$PREV_TAG" ]; then
  COMMIT_COUNT="$(git rev-list --count "${PREV_TAG}..HEAD")"
  echo "  Since:       ${PREV_TAG} (${COMMIT_COUNT} commit(s))"
  echo ""
  echo "Commits since ${PREV_TAG}:"
  git log --pretty=format:'  - %h %s' "${PREV_TAG}..HEAD" -n 20
  echo ""
else
  echo "  Since:       initial versioned release"
fi
echo ""

if [ "$DRY_RUN" -eq 1 ]; then
  echo "[dry-run] Would run:"
  echo "  git tag -a ${TAG} -m \"${MESSAGE}\" ${LOCAL_SHA}"
  echo "  git push ${REMOTE} refs/tags/${TAG}"
  exit 0
fi

if [ "$ASSUME_YES" -ne 1 ]; then
  read -r -p "Create and push tag '${TAG}' to '${REMOTE}'? [y/N] " reply
  case "$reply" in
    [yY]|[yY][eE][sS]) ;;
    *)
      echo "Aborted."
      exit 1
      ;;
  esac
fi

git tag -a "$TAG" -m "$MESSAGE" "$LOCAL_SHA"
git push "$REMOTE" "refs/tags/${TAG}"

echo ""
echo "Tag '${TAG}' pushed to '${REMOTE}'."
echo "GitHub Actions will build mcp-gen1 and mcp-gen2 and publish the release."
if command -v gh >/dev/null 2>&1; then
  REPO_SLUG="$(gh repo view --json nameWithOwner --jq .nameWithOwner 2>/dev/null || true)"
  if [ -n "$REPO_SLUG" ]; then
    echo "  Actions:  https://github.com/${REPO_SLUG}/actions"
    echo "  Release:  https://github.com/${REPO_SLUG}/releases/tag/${TAG}"
  fi
fi
