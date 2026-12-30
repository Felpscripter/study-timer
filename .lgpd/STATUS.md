# LGPD status — Study Timer

Proportional technical review on December 30, 2026, following the
structure of goul4rt/lgpd-skills (lgpd-audit, lgpd-data-mapping,
lgpd-privacy-policy, lgpd-legal-basis, lgpd-retention-erasure).
This is not legal advice and not a compliance certification.

## Profile

- Local-only desktop app (Windows and Linux), open source (MIT).
- No account, no server, no database, no analytics, no ads, no telemetry.
- The developer receives no user data from the app. There is no
  controller/operator processing of user data by the developer to govern.
- Data the user creates (session names and times) stays on the user's
  device under the user's control; it can become personal data only if
  the user writes identifying text into a session name.

## Code verification

Searched `apps/`, `packaging/` and `tools/` for network and tracking
APIs (`http`, socket, curl, QNetwork, WinHttp, analytics, telemetry,
firebase, sentry). Findings:

- Only runtime URL: `https://github.com/Felpscripter`, opened in the
  user's browser when the user clicks the footer link
  (`ShellExecuteW` on Windows, `QDesktopServices` on Linux).
- `curl` appears only in the AppImage build script (build-time tool
  download), never in the shipped app.
- No analytics, crash reporting, ads or tracking SDKs.

## Artifacts

- `PRIVACY.md` (root): user-facing privacy notice, English + Portuguese.
- `.lgpd/data-map.md`: inventory of local data and flows.
- `.lgpd/gaps.md`: item-by-item applicability of the 19 skills.

## Revisit if

Accounts, sync, cloud backup, telemetry, crash reports, ads or any
network feature are added. Any of those changes this assessment.
