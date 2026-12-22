# Usage statistics

What the launcher and the game tell Umami once a player allows it, and where to read it. The
[website's events](website.md#umami-events) belong to a second Umami website with its own ID.

## Consent

Usage statistics follow the same first-launch and Settings flow as CyberWorld Endless. **No thanks** has
initial focus. Escape or controller B declines the first time and cancels a settings change later. Closing the
window leaves an unanswered question for the next launcher visit. Direct starts skip the question and respect
the saved answer. Use `-launcher` to change it. Update checks and online map requests have separate controls.

Only the launcher writes the answer. The file `statistics` beside `config.cfg` must contain exactly one byte, `1` for
yes or `0` for no. Missing, unreadable and malformed files give no permission. Keeping it outside the cvars prevents a
running game's configuration write from restoring stale permission. Both processes check before queuing and
the worker checks again before each request. A request already in flight may finish. No queue survives exit.

## What is sent

`client/cl_statistics.c` posts to [Umami's collector](https://docs.umami.is/docs/api/sending-stats),
`https://umami.saschb2b.com/api/send`, over HTTPS without redirects, for the website
`1d2ce6ba-b6ea-41ec-9252-61b364d9dc30`. The tracking code Umami shows for that website is for web pages. Nothing here
uses it.

| URL | Sent | When |
|---|---|---|
| `/launcher` | page view, then `launcher-open` | Launcher opens with permission or the player allows sharing at the initial prompt |
| `/launcher` | `play-start`, `editor-start` | The launcher successfully starts the corresponding process |
| `/game` | page view, then `game-open` | The game client finishes initialization, including a direct start |
| `/game` | `local-session`, `remote-session`, `replay-start` | First active snapshot. Local includes a multiplayer host. Remote counts joining a host. Replay takes precedence over connection type. |

Every request has the version as its page title, such as `Open Work Work 0.22.0`. An event's data holds only `version`
and `platform`. The service receives the connection IP and the User-Agent `Mozilla/5.0 (<system>) OpenWorkWork`. The
client supplies no player identifier, chat, map name, path, save or replay contents.

## Reading it in Umami

- **Overview** counts players (visitors) and openings (views). It leaves out every visit without a page view.
  Releases 0.10.0 to 0.21.1 sent named events alone, so their players never appear there.
- **Events** counts each named event from every release. Its properties break them down by version and platform.
- **Sessions** and **Realtime** count both kinds. Realtime shows a start within seconds.
- Filter any of them by **Page title** for one version. A filter on the events' `version` property empties the Overview,
  because a page view has no properties. Releases up to 0.21.1 sent no title.

All of them hold only players who chose **Allow**, so they are a lower bound.

Umami takes the address and the User-Agent together for a visitor, anew each month. Up to 0.21.1 the User-Agent
carried the version, and one player going through three releases counted as three visitors. It now names the system
instead, in the words a browser uses, so Umami's operating system panel fills. Two players behind one address and on one
system count as one.

Keep the parentheses in the User-Agent. Umami answers a bot with 200 and `{"beep":"boop"}` and records nothing. Its
filter lets `Mozilla/5.0 (Linux) OpenWorkWork` through and takes `Mozilla/5.0 OpenWorkWork` for a bot (isbot 5.1.36 to
5.2.6).

## Testing it

`python3 tools/oww.py test commands 'launcher.statistics*'` exercises the prompt and captures the requests without
sending them. `python3 tools/oww.py test core 'replay_playback.*'` checks that playing many snapshots counts a single
start.

Test traffic does not belong on the live server. Two ways around it:

- **Is the website known there?** Post with the User-Agent `curl/8.0`. A known ID answers `{"beep":"boop"}`, an unknown
  one 400 `Website not found`. Neither is recorded.
- **What do its pages show?** Run `ghcr.io/umami-software/umami:3.4.0` with Postgres. On 2026-12-22 the live server's
  `script.js` was that version's. Put a TLS proxy that answers for `umami.saschb2b.com` in front of it, on a Docker
  network without internet access, and send from there. `/api/websites/<id>/stats` is the Overview's numbers. The
  requests of 0.21.1 gave 4 events and 0 visitors there.
