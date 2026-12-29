---
title: "Version Management and Releases"
description: "The previous two articles read the workflows into view; this one looks at how release lands: deploy.yml pushes to main and the site goes up on Pages, pdf.yml's publish job sends the full PDF set out as a rolling Release in the order draft, verify, finalize, 27 tags plus pdf-latest hold up the version sequence, and repo realities such as package.json's 0.10.0 not matching the tag sequence and there being no CHANGELOG file are stated as they are"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - advanced
  - 实战
difficulty: advanced
platform: host
cpp_standard: [20]
reading_time_minutes: 20
prerequisites:
  - "vol7 ch06 02: A case study: this repo's own workflows"
  - "vol7 ch06 01: GitHub Actions basics"
  - "vol7 ch05 03: Formatting and automation: leave layout to clang-format, leave checks to exit codes"
related:
  - "GitHub Actions basics"
  - "A case study: this repo's own workflows"
  - "Coverage and embedded testing"
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol7-engineering/chapter06-ci-release/03-versioning-and-release.md
  source_hash: d4f55d4a174908218592c4b40dda4472ea5d98eb2b33970b5a4859618a6a7735
  translated_at: '2026-12-29T06:42:49+00:00'
  engine: anthropic
  token_count: 6812
---

# Version Management and Releases

[Using this repo's workflows as a case study][case] walked through how the six files are organized, and left this article two directions on its way out: how commits get cut into versions, and how build outputs get shipped. This article picks up both, and the material is again our own repo's stock: the release chain in deploy.yml, the release section of the publish job in pdf.yml, the tags in git, plus that version field in package.json.

The syntax-level parts, name, on, jobs, you have already handled in [GitHub Actions basics][basics], and we won't repeat how to read them here. What we are looking at is the decisions the config makes: what triggers a release, what gets checked before one, where the released thing goes, and which file the version number lives in.

Release deserves an article of its own, and the reason is where mistakes land. A failed check keeps a PR inside the repo, and the damage stops at the review desk. Something released is already in readers' hands, so a bad release does not show up in your terminal, it shows up on someone else's download page. All that layer-by-layer checking in the publish job aims at one requirement: what ships has to be a complete set, and its source has to line up. We'll put that requirement out in the open, and every step after this can be checked against it.

## The two faces of release in this repo

Release in this repo takes two routes, and we call them two faces. One is the site: deploy.yml watches the push-to-main event, and once a commit lands on the trunk, build and deploy take over automatically. A few minutes later the site on Pages is the new one, and nobody had to approve anything along the way.

The other is the full PDF set: the publish job in pdf.yml waits for a human to click. We trigger it by hand, tick the publish parameter, pick all for the book selection, and it only starts once the conditions line up. When it finishes, it publishes the whole set of PDFs as a single Release on GitHub.

Both routes have a place in the CD terminology [the first article][basics] covered. The site side goes live on every merge with no human approval, which is the continuous deployment tier. On the PDF side, when to release and which books to release is decided by a maintainer by hand, which is on-demand versioned delivery. Terminology is terminology, though, and it is clearest to put it next to the config and compare:

| | Site | Full PDF set |
|---|---|---|
| File | deploy.yml | the publish section of pdf.yml |
| Trigger | push to main, automatic | manual with parameters, runs once the conditions line up |
| Destination | GitHub Pages, always latest | GitHub Release, filed under pdf-latest |
| Version view | recognizes only the latest version | every version carries a hash manifest you can check |

The differences between the two columns get unpacked paragraph by paragraph below. The two faces also need different permissions: the site group is pages: write, the PDF group is contents: write, and we'll match them up when we get to each job.

The two faces also ship on different terms. The site's version view recognizes only the latest: the Pages URL is always however the most recent deployment came out, and if a reader wants yesterday's site, Pages gives them no such door. The PDF side does versioned delivery: the whole set is tied to a tag, the Release page spells out which commit this version's source corresponds to, and the hash manifest for checking files is ready too.

The two kinds of action each get a file of their own in the repo, and the reasoning behind their triggers and organization was covered [in article 2][case]. This article pushes the lens in closer, at the release action itself: from one commit to the reader's hands, which gates it passes through, and what each gate stops.

## Push to main once, and what happens on the site side

When you merge a commit into `main`, GitHub receives a `push` event and starts `deploy.yml`. The first two comments, on lines 3 and 4 of the workflow, explain what it does:

```yaml
# Build on every push to main and deploy a one-off artifact to GitHub Pages without committing it to any branch.
# Before the first run, set Settings → Pages → Source to “GitHub Actions” (not “Deploy from a branch”).
```

Let's read those two comment lines. The first says where the output goes: the built site files are packed into a one-off artifact and handed to Pages for deployment, not committed into any branch. Git history therefore contains no site output, and the trunk stays clean. The price is that if you want to dig the site output files for some day out of git, you can't, since Pages keeps only the currently live version.

The second line is a note about a switch: if you replicate this whole chain in another repo, the Source item on the Pages page in the repo settings has to be GitHub Actions. The comment says nothing else will do, so when deployment won't start, remember to come back and check this item.

You can see how it runs in the Actions tab: the name Deploy VitePress is listed in the workflow list, and clicking into it gives you past runs. Under each run the build and deploy jobs sit side by side, and which run went through and which one fell over is clear at a glance. We're talking about the mechanism in the config here, and you'll get a feel for what the page looks like after one run.

Next comes the working part. The ten steps of the build job had their full text pasted [in article 2][case], and we won't repaste them. The outline in one sentence: install the environment, restore the build cache, run pnpm build to compile the site, and as the last step pack the output and upload it. Lines 68 to 71 of the original file:

```yaml
      - name: Upload artifact
        uses: actions/upload-pages-artifact@v3
        with:
          path: site/.vitepress/dist
```

The word artifact didn't get a detailed explanation [in article 1][basics], so we'll fill it in here: it is the mechanism Actions uses to store and pass along run output. The built files are handed to GitHub to keep, attached to that run's page, and cross-job handoff is what it is for.

build and deploy are two separate machines, and the site files build produces can't just be carried over to the deploy machine, so artifact is how the two jobs hand output off. What gets uploaded is the VitePress build output directory. In this job the freshly uploaded output only counts as packed, and the actual shipping belongs to the next job. Lines 73 to 82 of the original file:

```yaml
  deploy:
    needs: build
    runs-on: ubuntu-latest
    environment:
      name: github-pages
      url: ${{ steps.deployment.outputs.page_url }}
    steps:
      - name: Deploy to GitHub Pages
        id: deployment
        uses: actions/deploy-pages@v4
```

Those ten lines were covered from the organization angle [in article 2][case]. Here they appear in a different role, as the last link in the release chain. needs: build fixes the order: if the build didn't run, the deploy doesn't move a step. deploy-pages takes the artifact packed in the previous step, deploys it to Pages, and when it finishes writes the page URL into the environment's url. Open this run in the Actions tab and you can see the address, a direct line to the live site.

The failure path of the whole chain in one line too: if any step in build falls over, needs: build holds deploy back, deployment doesn't move a step, and what's live on Pages is still the last successful output.

This much we can relax about: the site won't go offline because of one failed build, and a broken version has no chance to get up there either.

Release-type actions have one more layer, the queueing. We'll look at lines 16 to 19:

```yaml
# Run one deployment at a time. Keep queued runs so the latest deployment goes through.
concurrency:
  group: pages
  cancel-in-progress: false
```

concurrency showed its name [in article 1][basics], and the use here is worth reading slowly. group: pages gives deployments a queue name: runs with the same name line up in the same queue, and only one is allowed to run in it at a time.

Push three commits in two minutes and three deployments take that same queue in turn. cancel-in-progress: false says the ones waiting don't get cancelled, and the comment spells out why: guarantee that the newest one deploys successfully. Every queued run gets its turn, and after the last one, what's live on Pages is the newest commit's site.

on also has a workflow_dispatch opening, covered [in article 1][basics]: you can manually rerun without pushing code. When deployment gets stuck, click once in the tab and you go through that entrance.

The site face's version view is complete at this point: only the latest counts, there is no history to look back on, and the site always equals what the trunk currently is. Want to go back to some version? That's the PDF side's business.

## Publish the full PDF set as a single Release

A Release is the release page GitHub provides for a repo. In the official docs' words, it packages the software together with release notes and downloadable files for readers, and its base is a git tag. We don't need to look elsewhere for an example of our repo's usage, since the publish job in pdf.yml is the real thing.

This job starts at line 304 of the original file and runs to its end, nearly four hundred lines, the longest single job among the six workflows. The length is itself a signal: every step of a public release has to be checkable, recoverable, and retractable. This article covers the trunk, and the full picture is in the original file. We'll list the publish job's steps in the original file's order as a map, with the step names as they appear there, so you can use it as a landmark when you read the original:

- Setup Node.js, installing the Node runtime.
- Refuse a stale default-branch build, a source self-check that refuses stale builds.
- Download every book from this run, collecting the books back from the artifacts.
- Assemble and verify the complete Release set, assembling, verifying, computing hashes, and assembling the manifest.
- Prepare a recoverable Release candidate, cleaning up the leftovers and creating a draft.
- Upload only missing assets, uploading only the attachments that are missing.
- Verify the complete remote candidate set, checking the remote side item by item.
- Finalize the rolling Release, moving the tag and finalizing the draft.
- Remove a failed candidate without touching the previous set, retracting the candidate on failure.
- Remove superseded owned assets, taking down the displaced old assets once the run succeeds.

Of the ten steps, the first four are prep, the middle three are the release proper, and the last three handle cleanup and retraction, and this article goes through them in that order.

The publish job's declaration section had its ten lines excerpted [in article 2][case]: needs hangs off two upstreams, plan and build, if pins three conditions, manual trigger, publish parameter ticked, book set to all, and permissions says contents: write. We'll go from the declaration forward and see what it does once running.

The declaration has two more spots, filled in here. timeout-minutes: 30 gives the whole job a thirty-minute limit, and past it the job is judged failed, because a release shouldn't wait forever.

One line on env: at the job level it sets <code v-pre>GH_REPO: &#36;{{ github.repository }}</code>, which the gh commands in the steps rely on to know which repo they're working in, and at the specific step <code v-pre>GH_TOKEN: &#36;{{ github.token }}</code> hands the credential in. gh is GitHub's official command-line tool, and among the six workflows only pdf.yml uses it: checking repo state and publishing Releases both go through it, and the repo name and token are handed in by GitHub at runtime, with no plaintext stored in the config.

The first gate is the source self-check, and we'll take lines 322 to 339 of the original file:

```yaml
      - name: Refuse a stale default-branch build
        id: source
        env:
          GH_TOKEN: ${{ github.token }}
          DEFAULT_BRANCH: ${{ github.event.repository.default_branch }}
        run: |
          set -euo pipefail
          current_sha="$(gh api "repos/${GITHUB_REPOSITORY}/git/ref/heads/${DEFAULT_BRANCH}" --jq '.object.sha')"
          if [[ "$current_sha" != "$GITHUB_SHA" ]]; then
            echo "Refusing to publish stale revision $GITHUB_SHA; ${DEFAULT_BRANCH} is now $current_sha." >&2
            exit 1
          fi
          source_date="$(gh api "repos/${GITHUB_REPOSITORY}/commits/${GITHUB_SHA}" --jq '.commit.committer.date')"
          [[ "$source_date" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}T ]] || {
            echo "Could not determine the source commit date: $source_date" >&2
            exit 1
          }
          echo "source_date=$source_date" >>"$GITHUB_OUTPUT"
```

The step's name translates to refusing a stale default-branch build. Read it the way [article 1][basics] taught: under run is the shell, and gh api asks which commit the default branch points at right now and compares it against this run's GITHUB_SHA. If the two differ, exit 1 and the whole job stops there. When would they differ? A release is triggered by a manual button press, and between the press and the job actually starting there may be queueing. If someone pushes to main in the meantime, the default branch's head moves forward and the source this build used has become old. If a PDF built from old source went out, what readers get wouldn't match what the repo currently looks like. On a run that truly doesn't line up, the tab shows the reason for refusal, since the script writes a sentence to the error output saying which side is the old SHA and where the default branch now is. This check stops exactly one thing: publishing an old version.

The weight of exit 1 was covered [in article 1][basics]: a non-zero exit code means the step failed, the job fails with it, and the later steps and everything downstream are skipped. Checks that must actually hold rely on this exit-code mechanism, and we already saw it once in the formatting article.

This source self-check lives in publish, and plan has a precheck of its own, mentioned [in article 2][case]: if the publish parameter is ticked, the book must be all, the language must be Chinese, and the trigger must be on the default branch. The two check different layers, since plan checks whether the parameters are configured right and publish checks whether the source lines up, and we need both to pass.

Parameters are filled in a form and the source is what actually happened in the repo, so a correct form doesn't mean main didn't move, and both checks stay.

If it lines up we keep going, and the script also stops to ask for this run's source commit date and stores it in outputs. We'll use it as the date when we assemble file names later.

The download further down has its own care. When the build section uploads each book as an artifact, the name carries the pdf prefix, the language, and the commit SHA. Publish matches the same pattern, so anything left over from a previous round or uploaded by another run won't match. outputs is the handoff point between jobs, which [article 2][case] covered, and expected_books and expected_count are what plan left here, which we take by name at this step.

Next is gathering the books. All the PDFs get downloaded back from this run's artifacts, so what arrives is only what this run produced. The list from the plan job says how many there should be and which ones, and the assembly script matches the names one by one. Lines 405 to 416 of the original file:

```yaml
          const expectedNames = expectedBooks.map((book) => `${book}-${language}-${dateStamp}-r${runNumber}.pdf`).sort()
          const pdfSources = walk('release-input').filter((path) => path.endsWith('.pdf'))
          const sourceByName = new Map()
          for (const source of pdfSources) {
            const name = basename(source)
            if (sourceByName.has(name)) throw new Error(`Duplicate PDF asset: ${name}`)
            sourceByName.set(name, source)
          }
          const actualNames = [...sourceByName.keys()].sort()
          if (JSON.stringify(actualNames) !== JSON.stringify(expectedNames)) {
            throw new Error(`Release set mismatch\nexpected: ${expectedNames.join(', ')}\nactual: ${actualNames.join(', ')}`)
          }
```

expectedNames is the should-arrive list assembled from the plan, actualNames is what actually came back from the artifacts, and the two lists get sorted and compared whole. One missing, one extra, one duplicate, none of it gets past, and it throws. What ships is the complete set, and if it can't be completed, nothing ships. That is the publish bottom line as we see it.

Once complete, there is still prep: every PDF gets its SHA-256 hash computed, and it goes out along with two pieces of metadata. Lines 436 to 439 of the original file:

```yaml
          const checksums = `${books.map(({ name, sha256 }) => `${sha256}  ${name}`).join('\n')}\n`
          const checksumsHash = createHash('sha256').update(checksums).digest('hex')
          const checksumsName = `SHA256SUMS-${language}-${shortRevision}-${checksumsHash}.txt`
          writeFileSync(join('release-assets', checksumsName), checksums)
```

SHA256SUMS is a manifest with a hash and a file name on each line. The file name carries the language, the first 12 characters of the source commit, and the manifest's own hash, so change one character of content and the name changes with it. That is what we check against.

There is also a manifest, a JSON-format list recording the tag name pdf-latest, the source commit's full SHA, the generation time, and each book's file name, byte count, and hash. A reader who wants to verify what they got can check each hash against SHA256SUMS line by line. Want to know which version is in hand? The manifest spells it out in full.

The manifest also carries a schemaVersion field with the value 2, and a comment line in the original records where it came from: the books' naming scheme changed from content-addressed to a readable date plus run number, and the list format went up a version along with it. Formats change, the field carries a version number, and when we write tools that read the manifest we tell the rules apart by it.

With everything ready, the release starts, and the method is worth a couple more looks. Lines 482 to 490 of the original file:

```yaml
          if ! gh release view "$RELEASE_TAG" >/dev/null 2>&1; then
            gh release create "$RELEASE_TAG" \
              --target "$GITHUB_SHA" \
              --draft \
              --title 'PDF books (rolling)' \
              --notes 'Complete offline PDF set. Use the attached manifest and SHA256SUMS file to verify revision and content.' \
              --latest=false
            echo true >"$created"
          fi
```

The first branch handles the mess a previous release left behind: if the pdf-latest Release exists and is still a draft, that means the last round of publishing broke halfway, so the draft gets deleted together with its tag, which is what --cleanup-tag does. Then it checks whether the Release exists and creates one if not. We'll read the arguments one by one: --target says which commit the tag lands on, --draft makes what gets created a draft, the title is PDF books (rolling), the sentence in --notes is the verification guidance for readers, and --latest=false means something else, that this release won't take the repo's latest slot.

The draft step is, we think, the most considered design in the whole flow. A release has to go all the way from download to upload to verification, and any step along the way can fail. A draft Release doesn't enter the public Releases list, and the workflow's own comment calls the finalize step the visibility commit, meaning visibility is committed at the moment of finalizing. Break halfway and readers still see the previous complete set of PDFs, and the half-finished thing never gets a chance to show.

This step also writes two small files to a temp directory, one recording whether this Release was newly created and one recording which attachments uploaded successfully. The failure cleanup steps later rely on them to decide boundaries, and we'll see the use then: what gets retracted is this run's candidate, and the previous complete set is not to be touched.

Before finalizing there is one more check in the same spirit as the opening one: check the default branch's head again and compare it against this run's GITHUB_SHA. If main moved during the release, the whole candidate is void and the job ends in error. Only after the check passes does the tag move. Lines 596 to 624 of the original file:

```yaml
          if gh api "repos/${GITHUB_REPOSITORY}/git/ref/tags/${RELEASE_TAG}" >/dev/null 2>&1; then
            # A transport error can happen after GitHub has applied a write.
            # Always read back the durable state instead of trusting only the
            # command exit status; the failure cleanup uses the same rule.
            gh api --method PATCH \
              "repos/${GITHUB_REPOSITORY}/git/refs/tags/${RELEASE_TAG}" \
              -f sha="$GITHUB_SHA" \
              -F force=true >/dev/null || true
          else
            gh api --method POST \
              "repos/${GITHUB_REPOSITORY}/git/refs" \
              -f ref="refs/tags/${RELEASE_TAG}" \
              -f sha="$GITHUB_SHA" >/dev/null || true
          fi
          committed_sha="$(gh api "repos/${GITHUB_REPOSITORY}/git/ref/tags/${RELEASE_TAG}" --jq '.object.sha')"
          [[ "$committed_sha" == "$GITHUB_SHA" ]] || {
            echo "Rolling tag did not commit the candidate: expected=$GITHUB_SHA actual=$committed_sha" >&2
            exit 1
          }

          if [[ "$CREATED" == "true" ]]; then
            # Publishing the already-complete draft is the visibility commit.
            gh release edit "$RELEASE_TAG" --draft=false --latest=false || true
            is_draft="$(gh release view "$RELEASE_TAG" --json isDraft --jq '.isDraft')"
            [[ "$is_draft" == "false" ]] || {
              echo 'The complete Release candidate is still a draft.' >&2
              exit 1
            }
          fi
```

This section is the core of rolling, so let's read along. If the tag already exists, PATCH it, pointing pdf-latest at this commit with force on. If not, POST a new tag ref. After touching it, don't let go, but read it back and verify immediately: if the SHA read back isn't this commit, error out. That transport error note in the comment means the network layer may report a false failure, and only the durable state read back counts.

CREATED is the flag recorded in the previous step, and only a newly created Release goes through draft finalization. Change --draft=false and it appears in the Releases list. A Release that was already public only gets its tag moved this round, with attachments and notes left alone, and the entrance readers see is always the same one.

The order matters here: wherever the tag points is where readers find "latest", so the tag is scheduled at the late stage of the flow. Attachments uploaded, hashes verified, draft complete, and only then does it move. Check the default branch once more before moving and read back to confirm right after, and with both ends held, the steps in between can be done with a free hand.

Failure and success each have a cleanup. The failure cleanup's name says it plainly, Remove a failed candidate without touching the previous set: retract this run's candidate and leave the previous complete set as it is. The two small files from the previous step come in handy here, and what to retract and what to keep follows the record.

The post-success wrap-up is called Remove superseded owned assets: take the old assets displaced by this round off the Release, so that when a reader opens the page, they always see the newest complete set.

Landing point: why permissions: contents: write must be granted becomes clear here. Publishing a Release, moving a tag, uploading attachments, and deleting attachments are all writes into repo contents, a different matter from deploy.yml's pages: write group, each configured for its own purpose.

## Tags in practice: the v0.x.y sequence and a rolling pdf-latest

Under the release layer sits git's own concept, so let's fill in tags: a tag is a name in git that points at a commit. Branches move forward with development while tags stay put, which amounts to marking a moment in the repo's history. A Release sits on a tag, and the official docs also note that tags and Releases can be created at different times, so their dates aren't necessarily the same.

For the repo's actual tags, we'll let a scan from 2026-12-01 speak: 27 in total. The first ten from the list:

```text
v0.14.0
v0.13.0
v0.12.0
pdf-latest
v0.11.0
v0.10.0
v0.9.0
v0.8.1
v0.8.0
v0.7.2
```

Apart from pdf-latest, the rest follow a three-part v0.x.y pattern, now up to v0.14.0, and scrolling down you can still count v0.7.2, v0.7.1 and the like.

The third part has moved too, since v0.8.1 against v0.8.0 is a fix in the patch position. Want to list your own repo's tags? One git tag and they're there.

On a GitHub repo page, Releases and Tags are two side-by-side entrances, the former listing releases and the latter listing tags. The official docs cover them in the same article precisely because a Release hangs on a tag, and scrolling the tag list is another route to finding a version.

What tags look like on the command line, a few of the most-used ones:

```sh
git tag                      # List all tags
git checkout v0.14.0         # Check out the source for a specific version
git tag -a v0.15.0 -m "..."  # Create an annotated tag
git push origin v0.15.0      # Pushing a branch doesn't push the tag. Push it separately.
```

git checkout with a tag name leaves the working tree on that version's source, and to see what a repo's files looked like at some version, that is the fastest route. In the tagging command, -a and -m go together: -a creates an annotated tag, and git stores a separate annotation object for it recording who tagged it and when. Without -a you get a lightweight tag, just a pointer to a commit. Which of the repo's 27 is which, git cat-file -t with the tag name will tell you, and this article won't verify each one, though you'll need it on your own repo.

One thing to note after checking out a tag: you are in detached HEAD state, and git itself will prompt you on the command line. If you change something and want to keep it, you have to create a branch to catch it. Use tags to read code and go back to a branch to change code, and that habit saves a lot of confused moments.

pdf-latest is the only one of the 27 not starting with v, and it is the RELEASE_TAG in the publish job. Other tags don't move once created, while this one rolls: every successful release round PATCHes it in finalize, pointing it at the newest commit. You can understand it as the name that "always points at the latest release".

Its purpose is to give readers a constant entrance: no need to remember whether the latest version is v0.14.0 or something else, since on the Releases page you go by pdf-latest and get the newest complete PDF set.

Rolling has a price, since the tag moves and what it gives isn't a permanent promise. [Article 2][case] pasted pdf.yml's concurrency control section, and the comment states the reason in the original: an old and slow release run must not move the rolling tag backwards after a newer run. Picture a late arrival: an old run sits outside the queue and can't get in, and by the time it gets around to moving the tag, pdf-latest gets carried back and readers following it get the old set instead. That's why release runs share one queue from the queueing step on, so the late old run never gets in. The details were covered [in article 2][case] and aren't re-unpacked here.

The version number also lives in another place, and we'll take line 3 of package.json:

```json
  "version": "0.10.0",
```

0.10.0 against v0.14.0 in the tag sequence, the two don't line up. This isn't an oversight: package.json's version is the site project's own npm version, governing the VitePress project's own iteration, and dependency upgrades and build adjustments both push it along. The release version sequence lives in tags and has its own rhythm. Two sets of numbers each go their own way, so when you look at the repo's version you have to be clear which set you're asking about. npm reads the version from this field, and installing dependencies and publishing npm packages both go by it. Our project doesn't publish an npm package, so the field serves only as the project's own version record.

You may have seen the word CHANGELOG in other projects, a file recording change history by version. Our repo has no such file, and on the scan day it truly didn't exist. What changed in each release lives in the Release page's notes, and the sentence in the publish job's --notes argument is the guidance for readers to check version and content. As for the archive of past versions, the git tag list plus the Releases page together are it.

Landing point: that is the actual state of version practice, with release numbering and archive in tags and the Releases page and the project's own version number in package.json. The two numbers not lining up is the reality, not a mistake somewhere. Look at both when you look at versions, and don't check one against the other.

All these facts we checked against the repo, and for your own recheck, git and package.json are enough.

## After release, what readers get

On the site side, a reader opens the Pages URL and sees the latest deployment. The address hangs in the deploy job's environment, and once deployment completes, the url in the Actions tab is the entrance.

Contributors submitting work meet the release chain most often. When you submit, a red check on the PR means merging can't proceed, and neither the site's release nor the PDF's release gets a turn. Half of the release chain's health is held up by those checks on the PR.

On the PDF side, a reader goes to the repo's Releases page, clicks into pdf-latest, and the attachments list holds the whole PDF set plus SHA256SUMS and manifest. Which version and how to verify are written in the manifest, and a reader who cares about content can check the hashes one by one, with the manifest also saying which commit that version's source corresponds to.

Let's land the verification action on a command. Download the Release page's attachments into one directory, go in, and run this (the manifest's file name carries the language, and the Chinese set is zh):

```sh
sha256sum -c SHA256SUMS-zh-*.txt
```

sha256sum -c reads exactly the SHA256SUMS format, one hash-and-filename pair per line, and the tool computes each local file's hash line by line to compare. All matching and it reports OK per line, one mismatch and it reports failure, and that is what we use to verify attachments.

The release page hangs the hash manifest in the attachments precisely for this step, and you don't need to change file names, since the manifest knows them itself.

At this point the main line of chapter 6 can be seen together: check workflows guard on PRs, merge into main once they pass, the site goes live automatically, and the full PDF set waits for a human to release with one click.

Release isn't the endpoint of the story, and how the site's own quality checks get going belongs to this chapter's last article, "The Documentation Site Quality Loop", to be updated per the plan. You can see the article list at the [chapter index][ch06-index], and once we finish updating that one, it takes its place.

## On reproducible output

This article's factual basis matches the previous two: all the YAML pasted into the body comes from the repo's .github/workflows/ original files, byte for byte, and each excerpt is marked with the original line numbers so you can line it up. The package.json line is excerpted verbatim too.

The tools in one pass: gh is GitHub's official command-line tool, sha256sum is a tool in GNU coreutils, and the -c behavior of checking against a manifest follows its manual, with sources collected at the end.

The version numbers get a note of their own: 27 tags, v0.14.0, package.json's 0.10.0, and the absence of a CHANGELOG file all come from a scan of the repo on 2026-12-01, and we rechecked on the day of writing, so you can check git tag and package.json on the spot. The order of the tag list is copied from the scan as-is, and the original didn't state its sorting basis, so your own listing may come out in a different order, while the numbers and the names aren't affected.

The runtime layer wasn't actually tested, since the writing environment can't reach GitHub, so the real runs of deployment and release never happened and the body doesn't treat run results as fact. The general mechanisms of Release and tag come from GitHub's official docs, with sources collected at the end. The draft and finalize behavior in pdf.yml is based on the workflow's original text and its own comments, which we went through section by section before writing.

The line-number recheck method too, in one sentence: when excerpting, we checked the original file's line numbers at that time. If the original updates later the numbers will drift, and when they don't line up, content wins. This article pastes no run output and has no screenshots, and what the release page and the Actions tab look like follows your own repo's reality.

## The accompanying example

This article's example is the repo's own files, one line each: deploy.yml handles the site's release chain, and push to main and build plus deploy walk the whole way. The publish section of pdf.yml handles versioned release, and the draft, verify, finalize order is all in the original file. Tags live in git, and one git tag lists all 27. package.json is at the repo root, and the version field is that 0.10.0. Want to match a section? Go back to the body and find the line numbers.

To replicate in your own project, the two files can serve as templates: for site release, follow deploy.yml's shape, tightening the trigger to the trunk and letting concurrency line deployments up in one queue. For a full-set release, follow the publish job's order, draft first, verify each book, finalize at the end. Each of those steps has its use, and drop any one and the risk goes back to readers.

Places to practice: set up a deploy.yml for your own docs repo, choosing GitHub Actions as the source when you turn on Pages. Set up a release job for your project's full-set output, copying the draft, verify, finalize order. Then cut a v0.1.0 tag in your repo and push it, create a release on the Releases page, and hang the attachments and hash manifest in place. After these steps, you'll have seen every field this article talks about in your own repo.

The repo you need for practice doesn't have to be big, and a docs repo with a few markdown pages is enough to run the whole chain through. Once it goes smoothly, move it onto your own C++ project.

## References

- [GitHub Actions official docs][actions-docs], the main entrance for permissions, concurrency, needs and those fields.
- [Workflow syntax reference][actions-syntax], where concurrency's group and cancel-in-progress and permissions item by item are all on this page.
- [GitHub Pages docs][pages-docs], the official explanation of the deploy-pages action and the Pages source setting.
- [About releases][about-releases], the official entry on the relationship between Releases and tags, and on attachments and release notes.
- [Managing releases in a repository][managing-releases], the operations page for drafts, editing, and deleting Releases.
- [Git basics · Tagging][git-tagging], tag types and operations, from the Pro Git open edition.
- [GNU coreutils manual][coreutils], the source for sha256sum and the -c verification behavior.

[basics]: 01-github-actions-basics.md
[case]: 02-workflow-case-study.md
[ch06-index]: index.md
[actions-docs]: https://docs.github.com/en/actions
[actions-syntax]: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
[pages-docs]: https://docs.github.com/en/pages
[about-releases]: https://docs.github.com/en/repositories/releasing-projects-on-github/about-releases
[managing-releases]: https://docs.github.com/en/repositories/releasing-projects-on-github/managing-releases-in-a-repository
[git-tagging]: https://git-scm.com/book/zh/v2/Git-%E5%9F%BA%E7%A1%80-Git-%E6%89%93%E6%A0%87%E7%AD%BE
[coreutils]: https://www.gnu.org/software/coreutils/manual/
