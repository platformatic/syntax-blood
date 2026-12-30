#!/usr/bin/env bash
set -euo pipefail

# One-time npm setup for syntax-blood, and optionally the first release.
#
# npm only accepts a trusted publisher for a package that exists, so for each
# package this publishes a placeholder version and then registers
# .github/workflows/publish.yml as its trusted publisher. npm asks for your
# 2FA code along the way. Steps that are already done are skipped, so the
# script can be run again after a failure.

REPO="platformatic/syntax-blood"
WORKFLOW_FILE="publish.yml"
PLACEHOLDER_VERSION="0.0.0-bootstrap.0"
# The root package and one package per target in package.json `napi.targets`.
PACKAGES=(syntax-blood syntax-blood-linux-x64-gnu syntax-blood-darwin-arm64)

usage() {
  cat <<'USAGE'
Usage: ./scripts/bootstrap-npm.sh [version] [--dry-run]

Arguments:
  version    After the setup, release this version (for example 0.1.0, or
             patch, minor, major) by running the publish workflow, and wait
             for it. Without it, only the npm setup is done.

Options:
  --dry-run  Change nothing: pass --dry-run to npm, and run the publish
             workflow with dry_run=true.
  -h, --help Show this help.

Requires npm 11.15.0 or later, logged in (`npm login`) to an account with 2FA
that may publish these packages, and the GitHub CLI (`gh`) when a version is given.
USAGE
}

version=""
dry_run=false
for arg in "$@"; do
  case "$arg" in
    --dry-run) dry_run=true ;;
    -h|--help) usage; exit 0 ;;
    -*) echo "Unknown option: $arg" >&2; usage >&2; exit 1 ;;
    *)
      if [ -n "$version" ]; then echo "Only one version may be given." >&2; exit 1; fi
      version="$arg"
      ;;
  esac
done

npm_flags=()
if [ "$dry_run" = true ]; then npm_flags+=(--dry-run); fi

if ! user=$(npm whoami 2>/dev/null); then
  echo "Not logged in to npm; starting \`npm login\`."
  npm login
  user=$(npm whoami)
fi
if ! npm trust --help >/dev/null 2>&1; then
  echo "This npm ($(npm --version)) has no \`npm trust\`. Install npm 11.15.0 or later." >&2
  exit 1
fi
if [ -n "$version" ] && ! command -v gh >/dev/null 2>&1; then
  echo "The GitHub CLI (\`gh\`) is needed to run the release workflow." >&2
  exit 1
fi
echo "npm user: ${user}"

workdir=$(mktemp -d)
trap 'rm -rf "$workdir"' EXIT

for name in "${PACKAGES[@]}"; do
  echo
  echo "== ${name}"

  if npm view "$name" name >/dev/null 2>&1; then
    echo "exists on npm, no placeholder needed"
  else
    echo "publishing placeholder ${name}@${PLACEHOLDER_VERSION}"
    dir="${workdir}/${name}"
    mkdir "$dir"
    cat > "${dir}/package.json" <<JSON
{
  "name": "${name}",
  "version": "${PLACEHOLDER_VERSION}",
  "description": "Placeholder for ${name}; see https://github.com/${REPO}",
  "license": "MIT",
  "repository": { "type": "git", "url": "git+https://github.com/${REPO}.git" }
}
JSON
    echo "Placeholder for ${name}. See https://github.com/${REPO}." > "${dir}/README.md"
    # npm also points `latest` at the first version of a new package; the
    # first real release moves it.
    (cd "$dir" && npm publish --access public --tag bootstrap ${npm_flags[@]+"${npm_flags[@]}"})
  fi

  if npm trust list "$name" 2>/dev/null | grep -q "$WORKFLOW_FILE"; then
    echo "trusted publisher already configured"
  else
    echo "registering ${REPO} ${WORKFLOW_FILE} as trusted publisher"
    if ! npm trust github "$name" --file "$WORKFLOW_FILE" --repo "$REPO" --allow-publish -y ${npm_flags[@]+"${npm_flags[@]}"}; then
      echo >&2
      echo "Could not register the trusted publisher for ${name}." >&2
      echo "- A 401 means the saved npm login cannot manage packages: run \`npm login\` and run this script again." >&2
      echo "- If the package already trusts something else, see \`npm trust list ${name}\` and remove it with \`npm trust revoke ${name} --id=<id>\`." >&2
      exit 1
    fi
    # npm asks for a pause between trust calls.
    sleep 2
  fi
done

echo
if [ -z "$version" ]; then
  echo "npm setup done. The first publish must succeed within 2 days, or the"
  echo "trust expires and has to be revoked and created again. Release with:"
  echo "  gh workflow run ${WORKFLOW_FILE} --repo ${REPO} --ref main -f version=0.1.0"
  exit 0
fi

echo "== release ${version}"
before=$(gh run list --repo "$REPO" --workflow "$WORKFLOW_FILE" --limit 1 --json databaseId --jq '.[0].databaseId // 0')
gh workflow run "$WORKFLOW_FILE" --repo "$REPO" --ref main -f "version=${version}" -f "dry_run=${dry_run}"

run_id=""
for _ in $(seq 1 30); do
  sleep 2
  run_id=$(gh run list --repo "$REPO" --workflow "$WORKFLOW_FILE" --limit 1 --json databaseId --jq '.[0].databaseId // 0')
  if [ "$run_id" != "$before" ] && [ "$run_id" != 0 ]; then break; fi
  run_id=""
done
if [ -z "$run_id" ]; then
  echo "The workflow run did not appear. Check https://github.com/${REPO}/actions" >&2
  exit 1
fi

gh run watch "$run_id" --repo "$REPO" --exit-status

if [ "$dry_run" = true ]; then
  echo "Dry run passed; nothing was published."
else
  echo "Released. Check with: npm view syntax-blood version dist-tags"
fi
