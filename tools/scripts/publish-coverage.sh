#!/usr/bin/env bash
# Publish only a validated five-file snapshot to an isolated generated branch.
# Run in the disposable checkout of the privileged main-only CI job; the input
# directory must be outside that checkout. Never force-push or modify main.
set -euo pipefail

repository=$1
publication=$2
revision=$3
branch=coverage-publication
files=(README.md lo6rs.svg lo6rs.md ilcpl.svg ilcpl.md)

for file in "${files[@]}"; do
    test -s "$publication/$file"
done
if [[ -n $(git -C "$repository" status --porcelain) ]]; then
    echo 'Coverage publication requires a clean disposable checkout.' >&2
    exit 1
fi

# Do not allow a late run for an older commit to overwrite newer coverage.
read_main() {
    git -C "$repository" ls-remote --refs origin refs/heads/main
}
remote_main=$(read_main)
if [[ ${remote_main%%$'\t'*} != "$revision" ]]; then
    echo 'Main has advanced; skipping obsolete coverage publication.'
    exit 0
fi

remote_branch=$(git -C "$repository" ls-remote --refs origin "refs/heads/$branch")
if [[ -n $remote_branch ]]; then
    git -C "$repository" fetch --depth=1 origin "refs/heads/$branch"
    git -C "$repository" switch --detach FETCH_HEAD
    # Fail rather than overwrite an unrelated branch that happens to share
    # this name. Only the five known generated paths are allowed.
    while IFS= read -r file; do
        case "$file" in
            README.md|lo6rs.svg|lo6rs.md|ilcpl.svg|ilcpl.md) ;;
            *) echo "Unexpected coverage publication path: $file" >&2; exit 1 ;;
        esac
    done < <(git -C "$repository" ls-files)
else
    git -C "$repository" switch --orphan "$branch"
fi

for file in "${files[@]}"; do
    cp "$publication/$file" "$repository/$file"
done
git -C "$repository" add -- "${files[@]}"
if git -C "$repository" diff --cached --quiet; then
    echo 'Coverage snapshot is already published.'
    exit 0
fi
git -C "$repository" -c user.name='github-actions[bot]' \
    -c user.email='41898282+github-actions[bot]@users.noreply.github.com' \
    commit -m "Publish coverage for $revision"
remote_main=$(read_main)
if [[ ${remote_main%%$'\t'*} != "$revision" ]]; then
    echo 'Main advanced during publication; skipping obsolete snapshot.'
    exit 0
fi
# A competing update is rejected by Git instead of being overwritten.
git -C "$repository" push origin "HEAD:refs/heads/$branch"
