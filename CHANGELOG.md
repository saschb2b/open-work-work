# Changelog

Open Work Work's releases, newest first. Bugs and ideas go to
[GitHub's issues](https://github.com/saschb2b/open-work-work/issues). Every pull request adds its entry under
`## Unreleased`; a release renames that heading to `## X.Y.Z (YYYY-MM-DD)`.

## Unreleased

- **Open Work Work is a Warcraft III–only fork of OpenRealm.** Reign of Chaos and The Frozen Throne are the one
  game now: the World of Warcraft and StarCraft II targets, their tools and the Galaxy script dialect are gone,
  which makes the engine smaller and every change easier to test. Network protocol 26: LAN games need every player
  on this build.
- **Builds are checked on Linux and Windows for every change.** Warnings fail the build, the whole test suite runs,
  and `make lint` guards file and function size, self-contained headers, documentation links and committed game
  data. Windows builds bundle their DLLs.
- **Agents can build, test and look at the game in one step.** `tools/oww.py` and the project MCP server
  (`.mcp.json`) build, run the tests or lint and answer with only the complaints, or start a menu or map with your
  own data and return a screenshot.
- **The LAN map browser no longer truncates long folder paths.** A folder whose path would not fit is left out of the
  list instead of being shown under a cut-off name.
