# Backport Status

Tracking the six stacked PRs porting generic improvements from the egg incubator firmware into this template.
Merge PRs in numerical order (1 through 6). Each branch is stacked on the previous PR's branch and targets `main`.

| # | Item | Branch | Status |
|---|------|--------|--------|
| 1 | Menu scrolling (4 rows) and reversed rotary encoder direction | `backport/1-menu-scroll-and-encoder` | In review (earlier in stack) |
| 2 | Optional post-configurator handler on menu items | `backport/2-post-configurator-handler` | In review (earlier in stack) |
| 3 | Global-variable (RAM) config entries via `.storage` | `backport/3-global-var-config` | In review (earlier in stack) |
| 4 | Duration helper (`ms_to_duration`) and configurator display updates | `backport/4-duration-and-display` | In review (earlier in stack) |
| 5 | Display task stack size raised to 8192 bytes | `backport/5-display-task-stack` | In review (earlier in stack) |
| 6 | Generalized opt-in servo position memory in NVS | `backport/6-servo-position-memory` | In review (this PR) |
