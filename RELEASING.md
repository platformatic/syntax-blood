# Releasing syntax-blood

A release publishes three npm packages at the same version:

| Package | Contents |
| --- | --- |
| `syntax-blood` | The JavaScript API and the loader. Depends on the two below as optional dependencies. |
| `syntax-blood-linux-x64-gnu` | The binary for Linux x64 (glibc). |
| `syntax-blood-darwin-arm64` | The binary for macOS arm64. |

## Cut a release

```sh
gh workflow run publish.yml --repo platformatic/syntax-blood --ref main -f version=patch
```

`version` is `patch`, `minor`, `major` or an explicit version such as `0.2.0` or `0.2.0-rc.1`. Add `-f prerelease=true` to publish under the npm `next` tag. Add `-f dry_run=true` to run everything except the push, the publish and the GitHub release.

The workflow, `.github/workflows/publish.yml`:

1. builds and tests on each target, then builds the release binary there;
2. bumps `package.json` and `package-lock.json` and creates the `Release vX.Y.Z` commit and tag;
3. assembles the platform packages with `napi-blood create-npm-dirs`, `artifacts` and `pre-publish`;
4. installs the packed tarballs in an empty project and highlights a snippet, to prove the published layout loads;
5. pushes the commit and tag, publishes the platform packages and then the root package with provenance, and creates the GitHub release.

A failure before step 5 leaves the repository and npm untouched. If publishing fails part-way, some packages exist at the new version and the tag is pushed; fix the cause and publish the missing packages by hand from a checkout of the tag, because the workflow refuses a version whose tag exists.

## One-time npm setup

Publishing uses npm trusted publishing (GitHub OIDC), so no token is stored in the repository. npm only lets you configure a trusted publisher for a package that exists, so each of the three packages needs a placeholder version first. One script does all of it, and optionally the first release:

```sh
./scripts/bootstrap-npm.sh 0.1.0
```

It logs you in to npm if needed, and for each package publishes `0.0.0-bootstrap.0` and registers `publish.yml` as the trusted publisher; npm asks for your 2FA code as it goes. Given a version, it then runs the publish workflow and waits for it. Without one it stops after the npm setup; release within two days so the first OIDC publish validates the configuration.

Steps already done are skipped, so the script is safe to run again. `--dry-run` changes nothing. The workflow file must keep the name `publish.yml`.

## Adding a target

Add the triple to `napi.targets` in `package.json` and a row to the `build` matrix in `publish.yml` (and to `ci.yml`), add the new `syntax-blood-<platform>` package to `PACKAGES` in `scripts/bootstrap-npm.sh`, and run that script again. The clean-project check in `publish.yml` runs on Linux x64 only.
