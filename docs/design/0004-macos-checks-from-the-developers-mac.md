# 0004: macOS checks from the developer's Mac

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-27 |
| **Updated** | 2026-12-27 |
| **Updated by** | [0029](0029-faster-ci.md) (when the hosted macOS job runs) |
| **Implemented in** | "Implement design 0004: macOS checks from the developer's Mac" (2026-12-27), and in the project-workflow plugin, "Vouch for a platform's checks from the pre-push hook" (2026-12-27) |
| **Updates** | [0002](0002-layout-build-and-dependencies.md) (CI on macOS and Linux) |

## Summary

A pull request waits for GitHub's hosted macOS runners, which are often scarce: pull request
5's macOS job sat queued while its Linux job had long passed. With this design, the
developer's Mac vouches for a pull request instead. When the pre-push hook passes on
macOS, it posts a commit status, `macos-local`, to the pushed commit, and branch
protection requires that status in place of the hosted macOS job. The hosted macOS job
still runs, after each merge to `main`, so a clean run still happens; it just no longer
blocks each pull request. Linux stays as it is.

## Motivation

0002 (D2) chose macOS and Linux, and its CI runs the pre-push checks on both, for every
pull request. Both are required. Hosted Linux runners start in seconds; hosted macOS
runners can wait for many minutes or hours, and the pull request waits with them. Yet
every push already ran the same checks on a Mac: the pre-push hook builds and tests
before git sends anything.

**Goals:**
- A pull request isn't blocked by a queue for hosted macOS runners.
- What is merged has still passed the checks on macOS, from the same `check.py
  pre-push` that CI runs.
- A clean macOS run, on a machine with nothing installed by hand, still happens on
  `main`.
- Nothing new is open to forks, and no runner runs on the developer's machine.

**Non-goals:**
- Windows (0002 deferred it).
- Pull requests from forks: nobody's Mac vouches for them. The maintainer can run the
  hosted macOS job on one by hand (D1).
- Speeding up the Linux job.

## Prior art

Opened on 2026-12-27.

- **The suggestion this comes from:** the agent in the Sonde session, asked about the
  same queue in Sonde's repository, proposed that the pre-push hook post a commit
  status, `macos-local`, and that a `ci-ok` job accept either it or the hosted macOS
  job. It noted the cost: the developer's machine, with its own installed tools,
  vouches, not a clean one. Sonde doesn't do it yet, so there is no code to reuse.
  *Used:* the status and its name. *Not suitable:* the `ci-ok` job (D3).
- **Sonde's design 0097, "Faster checks, in the hooks and in CI"**
  (`~/projects/qt-mcp/docs/design/0097-faster-checks.md`): it records which trees have
  passed the checks at a commit, so a push of the same tree doesn't run them again.
  Mote's `tools/check.py` has the same record (`passed_for_head`). *Used:* a push that
  skips the build because its tree passed at a commit vouches as well (D4).
- **GitHub, "Commit statuses"** (<https://docs.github.com/en/rest/commits/statuses>):
  - "Users with push access in a repository can create commit statuses."
  - There is a limit of 1,000 statuses per commit and context.
  - The page documents no error for a commit GitHub doesn't have yet. Reading the
    status of a commit that doesn't exist answers `pending`, with no statuses, rather
    than an error (tried on 2026-12-27). So the poster waits for the commit itself
    (D2), whatever the POST would do; the implementation checks what it does.

  *Used* (D2).
- **GitHub, "Available rules for rulesets"**
  (<https://docs.github.com/en/repositories/configuring-branches-and-merges-in-your-repository/managing-rulesets/available-rules-for-rulesets>)
  **and "Rules"** (<https://docs.github.com/en/rest/repos/rules>):
  - "Required status checks can be checks or statuses."
  - A required check's `integration_id` is optional: "the integration ID that this
    status check must originate from". With none, any source with write access sets it.
  - The docs don't say on which commit a pull request's required checks are read. Mote's
    own pull request 5 shows Actions attaching the `pull_request` jobs to the pull request's head
    commit (`head_sha`), not to the merge commit they build. So a status on the head
    commit counts.

  *Used* (D3).
- **GitHub, "Security hardening for GitHub Actions"**
  (<https://docs.github.com/en/actions/security-for-github-actions/security-guides/security-hardening-for-github-actions>):
  "self-hosted runners should almost never be used for public repositories", because
  anyone can open a pull request whose workflow then runs on the runner. *Not suitable:*
  a self-hosted runner on the Mac (D1, C).

## Decisions

### D1. Where a pull request's macOS check comes from

- **A (recommended): the developer's Mac, through a `macos-local` status; the hosted
  macOS job runs on pushes to `main`, and by hand.**
  - Branch protection requires `pre-push (ubuntu-24.04)` and `macos-local`.
  - The workflow's macOS job runs on `push` to `main`, and on `workflow_dispatch`, so
    the maintainer can run it on any branch: a fork's pull request, or one whose change
    may depend on something only the Mac has.
  - A failure of the hosted job on `main` is fixed in the next pull request, as any bug
    found after a merge is.

  This removes the wait and keeps the clean run, one merge later.
- B: keep the hosted job on pull requests, with a `ci-ok` job that passes when either it
  or `macos-local` has. The hosted job then still starts for every pull request, takes
  a runner when one is free, and its result arrives after the merge, or cancels with
  the next push.
- C: a self-hosted runner on the Mac. Clean CI, no queue, but GitHub's own advice is
  against it for a public repository: any pull request's workflow would run on it.
- D: as now. Simple, and each pull request waits.

*Decided (2026-12-27):* A, as recommended.

### D2. How the status reaches GitHub

- **A (recommended): the pre-push hook starts a poster in the background.**
  - When `check.py pre-push` passes, on macOS, it starts a detached process and
    returns, so the push goes on at once.
  - The process waits for the pushed commits to exist on GitHub (`gh api
    repos/{owner}/{repo}/commits/{sha}`, every 2 seconds, for at most 2 minutes), then
    posts `macos-local` as `success` to each (D4).
  - Its output goes to a log in `.git/` (`git rev-parse --git-path`), and
    `check.py vouch-log` prints it. If the push failed, the commits never appear and
    it gives up quietly.
  - `check.py vouch` runs the pre-push checks and then posts in the foreground, for a
    commit pushed with `--no-verify` or before this existed.

  A plain `git push` vouches, which is what makes it work every time. A hook can't post
  itself: it runs before git sends the commits.
- B: only `check.py vouch`, run by hand after pushing. Simpler, but easy to forget, and
  a forgotten one blocks the pull request as the queue did.
- C: a `mise run push` that pushes and then posts. Works, but `git push` from an editor
  or another tool wouldn't vouch.

*Decided (2026-12-27):* A, as recommended.

### D3. What branch protection requires

- **A (recommended): the status `macos-local` itself, with no integration named.**
  The ruleset's required checks become `pre-push (ubuntu-24.04)` (from GitHub Actions,
  as now) and `macos-local` (from any source). A status from any account with write
  access satisfies it; only the maintainer has write access.
- B: a `ci-ok` job in the workflow, required alone, which passes when the Linux job has
  and either the hosted macOS job or `macos-local` has. Its logic is visible in the
  workflow, but a job runs once: when the status arrives after it, it has to be run
  again, which needs a trigger on the status event and more code than D2.

*Decided (2026-12-27):* A, as recommended.

### D4. Which commits the Mac vouches for

- **A (recommended): only a pushed commit whose tree is the one the checks ran on.**
  - `check.py pre-push` checks the working tree. So it vouches only when the working
    tree and the index are `HEAD`'s (`git diff HEAD` is empty), and only for each pushed
    commit whose tree is `HEAD`'s tree. That is the usual case: pushing the branch you
    are on, with everything committed.
  - Any other pushed commit isn't vouched for, and the hook says so.
  - A push whose build and tests were skipped, because the same tree passed at a commit
    (0097's record, here `passed_for_head`), vouches too: the tree did pass on this Mac.
  - The status says what vouched, without naming the machine or its user: "check.py
    pre-push passed on macOS <version> (<arch>)".
  - Only on macOS: on Linux the hook posts nothing, since hosted Linux runners don't
    queue.
- B: vouch for every pushed commit. Simpler, and wrong: pushing another branch, or with
  changes not committed, would vouch for a tree that wasn't checked.

*Decided (2026-12-27):* A, as recommended.

### D5. Where the code lives

- **A (recommended): in the project-workflow plugin's `check.py`, turned on in
  `checks.toml`, and copied here.**
  - `checks.toml` gets a `[vouch]` table: the status's context (`macos-local`) and the
    platform it is posted from (`darwin`). Without the table, nothing is posted.
  - The plugin's `check.py` and its documentation change, and Mote copies them, as
    `developing.md` says to do for the shared tools. Sonde, which has the same queue,
    then gets it by setting its own `[vouch]`.
- B: a Mote-only script, `tools/vouch.py`, that the hook calls after `check.py`. Faster
  to land, but Sonde would copy it and the two would drift apart.

*Decided (2026-12-27):* A, as recommended.

## Design

The whole picture, as decided.

**A push from the Mac:**
1. `git push` runs `.githooks/pre-push`, which passes git's lines (local ref, local
   commit, remote ref, remote commit) on to `check.py pre-push`. Today the hook reads
   and drops them.
2. `check.py pre-push` runs the checks, as now. If they pass, `[vouch]` is set, the
   platform is macOS, and the working tree and index are `HEAD`'s, it picks the pushed
   commits whose tree is `HEAD`'s, and starts the poster for them, detached. It prints
   "macos-local: will post to 1 commit once GitHub has it" and exits 0.
3. Git sends the commits. The poster sees them on GitHub and posts `macos-local` as
   `success`, with the description from D4, through `gh api`, as the developer's `gh`
   account.
4. The pull request's checks are `pre-push (ubuntu-24.04)` from Actions and
   `macos-local` from the Mac. When both pass, it can be merged.

**After the merge:** the push to `main` runs both hosted jobs, Linux and macOS. A failure
there is reported on `main`'s commit, as now.

**By hand:** `python3 tools/check.py vouch` runs the pre-push checks and posts for `HEAD`,
in the foreground, if `HEAD` is on GitHub. The workflow's "Run workflow" button runs the
hosted macOS job on any branch.

**Changing over:** the ruleset changes once the code is on `main`. Until then, pull
requests keep needing the hosted macOS job.

**What it relies on:** `gh`, signed in with an account that has write access to the
repository. Without it, the poster logs why and posts nothing, and the pull request waits
for a vouch by hand or a hosted run.

## Implementation notes

From "Implement design 0004: macOS checks from the developer's Mac" (2026-12-27), which
copies the project-workflow plugin's "Vouch for a platform's checks from the pre-push
hook" (2026-12-27).

- **The workflow chooses its matrix by the event,** not with an `if` on the macOS job: a
  job's `if` can't see the `matrix` context, which GitHub expands after it. A pull
  request's matrix is Linux only; a push to `main` and "Run workflow" get both. The Linux
  job keeps its name, `pre-push (ubuntu-24.04)`, which the ruleset requires.
- **The hook now passes git's arguments and lines on.** `.githooks/pre-push` used to read
  git's lines and drop them; it now pipes them to `check.py pre-push REMOTE URL`, which
  vouches only when it is given them. CI and a run by hand give none, so they never
  vouch.
- **Copying the plugin's `check.py` brought its 0.3.0 checks too:** the roadmap check (an
  Accepted design must be linked from the roadmap) and `check.py roster --fix`. Mote's
  `[builtin]` table lists each built-in check's stages, so it gets `roadmap =
  ["pre-push"]`.
- **The scaffold takes a doubled brace for a placeholder.** The plugin's first version
  asked git for `f"{commit}^{{tree}}"`, and bootstrapping a project then failed with
  "answers missing: tree". It is written without an f-string now, with a comment.
- **A commit GitHub doesn't have:** `gh api repos/asgeir/mote/commits/<sha>` answers 422,
  "No commit found for SHA", so the poster waits on that. Whether a status posted before
  the push lands is refused wasn't tried; the poster never does it.
- **Tested in the plugin** (`tests/check_plugin.py`, with a fake `gh` on `PATH` that
  records its calls): a passing push posts to the commit it checked, under `[vouch]`'s
  context; `vouch-log` shows it; a pushed commit with another tree, a remote not on
  GitHub, CI, and changes not committed each post nothing, and say why; and a real `git
  push` to a local remote shows that the hook gives `check.py` git's arguments and lines.
- **The ruleset changes once this is on `main`,** as the design says: from requiring
  `pre-push (macos-15)` to requiring `macos-local` from any source.

- **A commit GitHub makes isn't vouched for.** "Update branch" on PR #15 made a merge
  commit on GitHub; the Mac had never checked it, so it had no `macos-local`, and branch
  protection blocked the pull request with every check shown green.
  `python3 tools/check.py vouch` on that commit unblocked it. The guide now says to merge
  `main` into a branch locally instead ("Say how to bring a branch up to date without
  losing the macOS status", 2026-12-27).

## Open questions

- Whether a commit status posted before GitHub has the commit fails, or is kept. D2
  waits either way; the implementation tries it once, to say in the notes.
- Whether Auto-fix in the Claude desktop app, which watches a pull request's checks,
  sees a status as it sees a check run.

## References

- [0002](0002-layout-build-and-dependencies.md), D2 (the platforms) and its CI.
- [developing.md](../guide/developing.md), "The checks and the git hooks".
- `.github/workflows/checks.yml` and the ruleset on `main` (id 30622441).
