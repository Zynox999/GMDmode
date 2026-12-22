# GMDmode Roadmap

This roadmap lists development stages. Items are planned, not implemented,
until their code and tests are merged.

## Stage 13.16 — Cancellable package downloads <completed>

- Add a cancellation token to the HTTPS download and verified-download APIs.
- Check cancellation between network reads and stop promptly when requested.
- Remove partial `.part` files and verification staging files after cancellation.
- Propagate cancellation through the package installer and report it separately from download errors.
- Add a Cancel control to the catalog installation window while keeping that control responsive during background work.

**Status:** implemented. The download API accepts an atomic cancellation token,
the WinHTTP read loop checks it, temporary download files are cleaned up, and
the catalog UI exposes a Cancel install button.

**Acceptance criteria:** met for download cancellation.

## Stage 13.17 — Cancellable extraction and installation <completed>

- Propagate the same cancellation token through archive extraction and package installation.
- Check cancellation between archive entries and before the final install operation.
- Clean up temporary extraction directories on cancellation.
- Ensure cancellation cannot leave a half-installed mod directory or overwrite an existing mod.

**Status:** implemented. The extractor checks the shared atomic cancellation
token between archive entries and during 64 KiB Stored/Deflate processing
chunks. Any cancellation removes the staging directory; the installer checks
again before publishing the extracted package.

**Acceptance criteria:** met for extraction cancellation. Cancellation is
cooperative and takes effect at the next extraction chunk or entry boundary;
once the final manager install operation begins, it is allowed to finish to
avoid interrupting its filesystem changes.

## Stage 13.18 — Runtime integration research and compatibility boundary <completed>

- Document the current native module API and the fact that modules load into the GMDmode process.
- Research legitimate Geometry Dash integration options without assuming the existing loader is game-compatible.
- Define a separate integration test plan and explicit compatibility requirements before implementing any game-facing loader.
- Keep the standalone manager usable when game integration is unavailable.

**Status:** documented in [INTEGRATION.md](INTEGRATION.md) and
[MOD_API.md](MOD_API.md). The support matrix explicitly marks Geometry Dash
runtime integration, Geode package compatibility, and GMDmode Android/iOS
integration as not implemented. The document records upstream Geode platform
information as external context, not as a GMDmode capability.

**Acceptance criteria:** documentation separates implemented manager features
from proposed game integration. No game or platform compatibility is claimed
without a reproducible test.
