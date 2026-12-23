# CLAUDE.md

@AGENTS.md

## Working with Claude Code

- **Commit and push only when asked,** and never force-push without explicit approval.
- **Ask before deciding conventions or architecture:** when a change needs a decision that the docs do not settle (a new layer, a naming rule, removing a feature), ask instead of picking one.
- **Report verification honestly:** say which presets and checks were run, and what was not verified (e.g. editor or debugger behaviour that builds and CI cannot show).
- **Keep scratch builds outside the repository's tracked paths:** use `build-*` directories, which are ignored, and remove them when done.
