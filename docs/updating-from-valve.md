# Updating umu-runtime to a new Valve release

umu-runtime follows Valve's **steamrt4** (Steam Linux Runtime 4): the
version Steam currently runs Proton in, including bleeding-edge. When Valve
publishes a new steamrt4, follow these steps to build and publish the
matching umu-runtime. A full update takes about an hour, mostly waiting for
GitHub Actions.

Our version is always Valve's version plus one number for our rebuilds:
Valve's `4.0.20261110.268882` becomes our `4.0.20261110.268882.1`.

## This normally happens by itself

**Follow Valve updates** (`.github/workflows/valve-sync.yml`) checks Valve's
latest steamrt4 every hour. When there is a new one, it does steps 2 to 8 on
its own: `scripts/valve-sync.py` updates `packages.list` and our forks and
pushes the result, then the import, package, image and runtime builds run one
after another, and the runtime is published to GitHub and the R2 mirrors.

When a fork conflicts with Valve's new code, Valve's side of each conflicting
part is taken (our other changes in the file stay, and changelogs keep the
entries of both), and `scripts/rebrand.py` renames the result. The update
stops instead, without pushing anything, if:

- conflict markers are left;
- a program doesn't apply the umu aliases;
- `rebrand.py --check` finds a Steam or Valve name it didn't find before (add a
  rule to `scripts/rebrand.py`);
- a copyright, author or signature line naming Steam or Valve in Valve's code
  was changed or lost.

If anything fails, an issue **Automatic update to Valve steamrt4 <version>
failed** links to the run. Later runs leave that version alone until the issue
is closed. Fix the cause, finish the update by hand from the step that failed
(the steps below), then close the issue.

To try what the update would do on your machine, without pushing:

```sh
python3 scripts/valve-sync.py --dry-run
```

The rest of this page is the same update done by hand.

---

All "Run workflow" steps are in this repository's **Actions** tab: pick the
workflow on the left, then **Run workflow** on `main`.

> Always start a **new run** with "Run workflow". "Re-run jobs" repeats an
> old run with the old commit, so it misses any changes you pushed since.

---

## 1. Check for a new Valve version

```sh
curl -s https://repo.steampowered.com/steamrt4/images/latest-public-beta.txt
```

Compare it with the `# image-version` line in `packages.list`. If they are
the same, there is nothing to do.

## 2. See what changed in Valve's sources

Valve's image contains hundreds of plain Debian packages; we only rebuild
the ones Valve builds itself (their version contains `steamrt` or `srt`,
plus Valve's own projects). This lists those for the old and the new
version and shows the differences:

```sh
OLD=4.0.20261110.268882        # image-version in packages.list now
NEW=4.0.20261124.270000        # from step 1

for v in $OLD $NEW; do
    curl -s https://repo.steampowered.com/steamrt4/images/$v/sources/Sources.gz \
        | gunzip | awk '/^Package:/{p=$2} /^Version:/{print p, $2}' | sort -u \
        | grep -E ' .*(steamrt|srt)|^(steamrt|steam-runtime-tools|steamrt-archive-keyring|steamrt-updatelevel|deb-build-snapshot) ' \
        > /tmp/$v.txt
done
diff /tmp/$OLD.txt /tmp/$NEW.txt
```

Each `<` line is the old version, each `>` line the new one. For example:

```
< libsdl3 3.4.18+ds-1+steamrt4.1
> libsdl3 3.4.20+ds-1+steamrt4.1
< steam-runtime-tools 0.20261007.0
> steam-runtime-tools 0.20261110.0
```

What to do with what you see:

| What you see | What to do |
|---|---|
| A package that is already in `packages.list` has a new version | Nothing: step 4 picks it up. |
| A package only on a `>` line (new in Valve's list) | Add a line for it to `packages.list`: `rebuild`, stage `1`, or stage `2` if it needs another of our packages to build (like the `libsdl3-*` ones). |
| A package only on a `<` line (Valve dropped it) | Delete its line from `packages.list`. |
| `steamrt` or `steam-runtime-tools` changed | Also do step 5 for that fork. |
| `steamrt-archive-keyring` changed | Nothing: our `umurt-archive-keyring` only holds our own key. |

## 3. Bump the version in packages.list

Edit the `# image-version` line in `packages.list` to the new version and
commit it, with any package-list changes from step 2:

```sh
git commit -am "Follow Valve steamrt4 $NEW"
git push
```

## 4. Mirror Valve's sources

**Run workflow → Import upstream sources** (leave the version empty).

It copies the source of every package we build into the release
`upstream-<version>`. Every later build uses that release, not Valve's
server, so it keeps working if Valve removes old versions.

## 5. Update our forks (only when step 2 showed they changed)

Three folders are our forks of Valve's own projects:

| Folder | Valve project | Tag to use |
|---|---|---|
| `umurt/` | `https://gitlab.steamos.cloud/steamrt/steamrt.git` | `steamrt/4.<version>`, the `steamrt` version from step 2 |
| `umu-runtime-tools/` | `https://gitlab.steamos.cloud/steamrt/steam-runtime-tools.git` | `v<version>`, the `steam-runtime-tools` version from step 2 |
| `flatdeb-umu/` | `https://gitlab.steamos.cloud/steamrt/flatdeb-steam.git` | its newest `v…` tag (it isn't in the image's sources, so check it now and then; it only changes how images are built) |

`umurt-archive-keyring/` is not a fork to update: it only holds our own key.

For each fork that changed:

1. **Pull Valve's version.** This needs `git subtree` (on Fedora:
   `sudo dnf install git-subtree`):

   ```sh
   git subtree pull --squash --prefix=umu-runtime-tools \
       https://gitlab.steamos.cloud/steamrt/steam-runtime-tools.git v0.20261124.0
   ```

2. **Fix conflicts**, if git reports any. They happen where Valve changed a
   line we had renamed. Take **Valve's** version of the line; step 3 renames
   it again. Two exceptions, keep **ours** for:
   - lines containing `rebrand:keep` (our umu alias code), and
   - the top entry of `debian/changelog` (fixed in step 5).

3. **Rename Valve's new code** and check nothing was missed:

   ```sh
   python3 scripts/rebrand.py umu-runtime-tools umurt flatdeb-umu umurt-archive-keyring
   python3 scripts/rebrand.py --check umu-runtime-tools umurt flatdeb-umu | head -40
   ```

   `--check` lists every remaining "steam"/"valve" name. Most are kept on
   purpose (see `docs/rebrand.md`). Look for new ones that should have been
   renamed; if you find any, add a rule to `scripts/rebrand.py` and run it
   again.

4. **Check the umu aliases are still set up.** Every program must call
   `_srt_setenv_apply_umu_aliases ()` at startup. This lists programs that
   don't, and should print nothing:

   ```sh
   git grep -L "_srt_setenv_apply_umu_aliases" -- \
       $(git grep -l "_srt_setenv_disable_gio_modules ();" umu-runtime-tools | grep -v /tests/)
   ```

   For each file it prints (a program Valve added), add
   `_srt_setenv_apply_umu_aliases ();` near the top of its `main()`,
   **before** the program first saves its environment with
   `g_get_environ ()`. Programs save it to pass to the processes they
   start; if the aliases come later, those processes only see the umu
   names. Look at `pressure-vessel/adverb.c` for an example.

5. **Put our changelog entry on top** of `debian/changelog`, with Valve's new
   version plus `+umu4.1`:

   ```
   umu-runtime-tools (0.20261124.0+umu4.1) umurt4; urgency=medium

     * Update to upstream steam-runtime-tools v0.20261124.0.

    -- Open-Wine-Components <umu-runtime@users.noreply.github.com>  Tue, 24 Nov 2026 12:00:00 +0000
   ```

   (`date -R` prints the date in the right format.) For `umurt/` the name is
   `umurt` and the version looks like `4.20261124.0+umu4.1`.

6. **Commit and push:**

   ```sh
   git add -A && git commit -m "Update umu-runtime-tools to upstream v0.20261124.0"
   git push
   ```

## 6. Build the packages

**Run workflow → Build packages** with packages `all`.

It rebuilds every package from step 4 and our forks for amd64, i386 and
arm64. When it succeeds, **Publish apt repository** runs by itself and puts
them in our apt repository. Wait for both to finish (mesa takes the
longest).

If a single package fails, you can fix it and run **Build packages** again
with just that package's name instead of `all`.

## 7. Build the images

**Run workflow → Build images**, revision `1`.

This builds the runtime's file system (Debian 13 plus our packages) for
amd64+i386 and for arm64. Write down the **run id**: it is the number at the
end of the run's address, e.g. `.../actions/runs/47710505841`.

## 8. Build and publish the runtime

**Run workflow → Build runtime**:

- **images_run_id**: the run id from step 7
- **publish**: on

This builds pressure-vessel, assembles `UmuLinuxRuntime_4.tar.xz` and
`UmuLinuxRuntime_4-arm64.tar.xz`, uploads them to the release
`umurt4-<version>`, and updates
`umurt4/images/latest-public-beta.txt` on GitHub Pages. Then its `r2` job
copies the release to every Cloudflare R2 mirror (`publish-r2.yml`): that is
where umu-launcher downloads from.

To copy a release to the mirrors again (a mirror was added, or an upload
failed): **Run workflow → Publish runtime to R2** with its version.

Want to look before publishing? Run it with **publish** off first: the
archives are then a downloadable artifact of the run. Run it again with
**publish** on when you are happy.

## 9. Check the result

```sh
# Every mirror names the new version
for r in enam wnam eeur weur apac oc; do
    echo "$r: $(curl -s "https://$r-umu.openwinecomponents.org/umurt4/images/latest-public-beta.txt?x=$RANDOM")"
done

# Pages names the new version
curl -s https://open-wine-components.github.io/umu-runtime/umurt4/images/latest-public-beta.txt

# The archive downloads and matches its checksum
V=$(curl -s https://open-wine-components.github.io/umu-runtime/umurt4/images/latest-public-beta.txt)
R=https://github.com/Open-Wine-Components/umu-runtime/releases/download/umurt4-$V
mkdir -p /tmp/umurt-check && cd /tmp/umurt-check
curl -sLO $R/SHA256SUMS && curl -sLO $R/UmuLinuxRuntime_4.tar.xz
sha256sum -c --ignore-missing SHA256SUMS

# It runs
tar -xJf UmuLinuxRuntime_4.tar.xz
UmuLinuxRuntime_4/run -- cat /etc/os-release     # shows Umu Runtime 4 and the new BUILD_ID
```

umu-launcher users get the new version automatically the next time they
start a game: umu-launcher reads `latest-public-beta.txt` from the closest
mirror, sees a higher version and downloads it.

Finally, test one game through umu-launcher with GE-Proton or UMU-Proton.

---

## Rebuilding without a new Valve version

To ship a fix of our own (a rename fix, a change in one of our forks) on the
same Valve version:

1. Commit and push the fix.
2. If it changes a package: **Build packages** with that package's name.
3. **Build images** with the next revision: `2`, then `3`, and so on.
4. **Build runtime** with that run id and **publish** on.

The version becomes `4.0.20261110.268882.2`, which umu-launcher sees as
newer than `.1`.

## When something goes wrong

| Problem | Cause and fix |
|---|---|
| The fix you pushed has no effect on a failed run | You used "Re-run jobs", which reuses the old commit. Start a new run with **Run workflow**. |
| **Import upstream sources** fails to download | The version in `packages.list` is mistyped, or Valve's image has no `sources/` yet. Check the address from step 2 in a browser. |
| **Build packages**: `patches/base-files/apply.sh` fails | Valve changed `base-files`. The script stops when a Steam/Valve name is left after renaming; update its `sed` lines for the new names. |
| **Build packages**: a package can't find a build dependency | It needs another of our packages first: give it stage `2` in `packages.list`. |
| **Build images** fails with `Unable to locate package umurt-...` | **Build packages** or **Publish apt repository** didn't finish. Check both succeeded, then run **Build images** again. |
| **Build images** (arm64) fails in `systemd-nspawn` | The arm64 runner has no KVM; `scripts/build-image.sh` works around it. Paste the lines before the error into an issue. |
| **Build runtime**: "Image versions differ" | The amd64 and arm64 images came from different runs or revisions. Run **Build images** once more for both. |
| `BUILD_ID must be dot-separated numbers` | The revision must be a plain number (`1`, `2`, ...). |
| The new version doesn't reach umu-launcher | Check step 9's first command. If it shows the old version, the publish job of **Build runtime** failed; run it again with **publish** on. |
| A mirror shows the old version, or **Publish runtime to R2** fails | Check the `R2_*` secrets and the `R2_MIRRORS` variable (bucket names), then **Run workflow → Publish runtime to R2** with the version. |

## Where things are

| What | Where |
|---|---|
| Valve's version we follow | `# image-version` line in `packages.list` |
| Packages we build | `packages.list` |
| Mirrored Valve sources | release `upstream-<valve version>` |
| Our packages | `https://open-wine-components.github.io/umu-runtime/umurt4/apt` |
| Runtime archives | release `umurt4-<our version>` |
| Version umu-launcher downloads | `umurt4/images/latest-public-beta.txt` on the R2 mirrors (and Pages) |
| Runtime files umu-launcher downloads | `umurt4/images/<version>/` on the R2 mirrors `{enam,wnam,eeur,weur,apac,oc}-umu.openwinecomponents.org` |
| R2 upload settings | secrets `R2_ACCOUNT_ID`, `R2_ACCESS_KEY_ID`, `R2_SECRET_ACCESS_KEY`; variable `R2_MIRRORS` |
| Rename rules | `scripts/rebrand.py`, explained in `docs/rebrand.md` |
