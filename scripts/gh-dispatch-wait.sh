#!/bin/sh
# SPDX-License-Identifier: MIT
#
# gh-dispatch-wait.sh WORKFLOW [-f key=value ...]
#
# Start a workflow_dispatch run of WORKFLOW on main, wait for it to finish,
# and print its run id. Fails if the run doesn't succeed. Needs GH_TOKEN with
# actions: write, and GITHUB_REPOSITORY.
set -eu

workflow=$1
shift

since=$(date -u +%Y-%m-%dT%H:%M:%SZ)
gh workflow run "$workflow" --repo "$GITHUB_REPOSITORY" --ref main "$@" >&2

# The new run shows up after a few seconds: the newest dispatch run of this
# workflow created since we asked for it.
run=
for _ in $(seq 1 60); do
    sleep 5
    run=$(gh run list --repo "$GITHUB_REPOSITORY" --workflow "$workflow" \
        --event workflow_dispatch --limit 20 \
        --json databaseId,createdAt \
        --jq "[.[] | select(.createdAt >= \"$since\")] | sort_by(.createdAt) | last | .databaseId // empty")
    [ -n "$run" ] && break
done
if [ -z "$run" ]; then
    echo "::error::$workflow: no run started" >&2
    exit 1
fi

echo "$workflow: https://github.com/$GITHUB_REPOSITORY/actions/runs/$run" >&2
gh run watch "$run" --repo "$GITHUB_REPOSITORY" --interval 60 --exit-status >/dev/null || {
    echo "::error::$workflow failed: https://github.com/$GITHUB_REPOSITORY/actions/runs/$run" >&2
    exit 1
}
echo "$run"
