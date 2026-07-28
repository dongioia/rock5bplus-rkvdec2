# CLAUDE.md — repository context for AI agents

<!--
  Tracked on purpose. This file carries ONLY public, non-sensitive project context,
  so that cloud/web sessions — which clone the repo fresh and have no local state —
  start with it already loaded.

  Personal agent configuration stays OUT of git: local hooks, session memory, MCP
  servers and API keys belong in CLAUDE.local.md, .claude/ or .mcp.json, all of
  which are gitignored. Never move any of that into this file.
-->

## Author identity — one person, several names

**`Sav`, `dongioia` and `Francesco Saverio Pavone` are the same person**: the owner and
sole author of this repository. Treat every occurrence as first-party work, never as an
outside contributor.

| Form | Where it appears |
|---|---|
| `Sav <62543096+dongioia@users.noreply.github.com>` | git author on most of the history; `Maintainer:` line in `pkgbuild/PKGBUILD` |
| `dongioia` | GitHub handle — repo and release URLs, the forks `dongioia/libva-v4l2-request` and `dongioia/sbc-pkgbuilds`, `@author` in `scripts/yt-mpv-vp9.user.js`, author line in `docs/chromium-v4l2-rk3588-analysis.md` |
| `Francesco Saverio Pavone <pavone.lawyer@gmail.com>` | git author on part of the history; the identity used upstream on LKML — e.g. the `Tested-by` on `media: rkvdec: fix PM runtime teardown ordering in remove`, and every `lore.kernel.org` link that queries `pavone.lawyer@gmail.com` |
| `sav` | **not** an authorship name — it is the SSH login on the Rock 5B+ board (`scripts/deploy.sh`, deployment notes) |

What follows from this when reading or writing the docs:

- The entries under README `## Beryllium OS contributions` and `## Changelog` that mention
  `Pavone`, or link a lore thread with that address, are this repository's own upstream
  work. Same for the `dongioia/*` forks and the GitHub releases.
- The genuine third parties are the people credited under README `## Credits` — Jonas
  Karlman (Kwiboo), Detlev Casanova, Cristian Ciocaltea, chewitt, sky-rk3588 (Igor
  Paunovic), amazingfate (Jianfeng Liu), dvab-sarma and the others listed there.
- Do not normalise the three names into one spelling across history or docs, and do not
  describe them as separate contributors, co-authors or a team.
- Commits keep using the author identity already configured for the repo; do not attribute
  work in this tree to a third party on the basis of the name alone.
