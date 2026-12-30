# 0001 • Pin the RaySynapse fork

Accepted for the Day 1 baseline.

## Decision

The game takes its starter and both players from [the project fork](https://github.com/creditunionfruitfly/raysynapse/tree/aerialcommandos). The branch `aerialcommandos` starts at upstream [v0.1.0-alpha.13](https://github.com/georgevibing/raysynapse/releases/tag/v0.1.0-alpha.13). Its peeled commit is `d7ee6189762ca53216cab1b38fe67cad9411c189`. The full commit in [raysynapse.json](../../raysynapse.json) makes a clean build reproducible while the branch moves. The fork lets the Engine Engineer test the [four planned patches](../../README.md#fork-patches) before upstream adopts them. No engine patch is needed for the first flight.

## Boundaries

Only the Engine Engineer changes the fork, on `aerialcommandos`. Leave `holdmyhand` alone. Keep the MIT notice, follow the renderer's contributor rules, and make each patch a generic capability driven by caller data. Game code and content stay here. Ship a fallback for any enhanced technique. Run the renderer suite and the patch tests on Windows and WebGPU, offer each patch upstream, and record its full commit, purpose, test evidence and upstream status in the [patch log](../engine/patches.md). `pnpm check` compares the log with the branch, including commits ahead of the game.

## Upgrade or roll back

Use `./dev help` for command help. In this starter, `./dev upgrade --help` resolves the fork’s default branch and writes its revision to the project. Always pass the full approved hash when upgrading.

1. Write a new decision with the candidate, benefit, compatibility risks, test plan and last working pin. Fetch the tag from upstream and verify its peeled commit. Check the fork history and account for each patch, including any now provided upstream.
2. In a clean game branch, run `./dev upgrade <full-fork-commit> --json`. Review the starter comparison. Preserve the managed notes, keep the generated hosts intact and leave the engine cache to the CLI. Never commit local overrides.
3. Run the [CPU and package checks](../../README.md#getting-started), the Loofah flight and `./dev check --all --json` on the reference PC. Confirm the web package also works under the Pages subfolder. Include both players' evidence and the updated log for Master and Engine review.
4. If the candidate regresses, keep the previous pin. For a published regression revert the game upgrade, verify the old full commit with the same checks and republish through Pages. Preserve the fork history.
