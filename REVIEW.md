# Review guide

Every PR is reviewed before it is merged (`RULES.md`). The reviewer gets the PR's intent, its diff,
the repository and this file. The owner does not read code; this review is the second reader.

## What failure looks like here

A phone's camera fails without a word, and every app that uses this library fails with it.

- **Not let go:** the camera stays open behind another app, after `active` went false, or after an error.
- **Not back:** no picture after the app returns, after a lost camera, after a permission just given.
- **Threads:** a callback that reaches an object already gone; the page waiting for the system.
- **Memory:** pictures that pile up; a lent picture used after the camera has it back, or never given back.
- **Wrong half:** code of one system built for the other.
- **An app's own:** a text, folder or page of an app in here.
- **Lies:** `README.md` or comments the code contradicts.

## What to skip

Formatting, and `tools/structure-check.py` (a synced copy).

## How to report

- Every finding names file and line and the input or order of events that goes wrong. No guess.
- Labels: **Wichtig** (fixed or answered before the merge), **Kleinigkeit** (optional, at most five),
  **Bestand** (there before this PR).
- The report starts with the count, e.g. "2 Wichtig, 1 Kleinigkeit".
