# Applicability of the 19 LGPD skills — Study Timer

Proportional assessment. "N/A" means the subject does not exist in this
app today, with the reason. Revisit if a network/account feature ships.

| Skill | Applies? | Reason / action |
| --- | --- | --- |
| lgpd-audit | Done | This review; artifacts in `.lgpd/` |
| lgpd-data-mapping | Done | `.lgpd/data-map.md` |
| lgpd-privacy-policy | Done | `PRIVACY.md`, English + Portuguese |
| lgpd-legal-basis | N/A | Developer processes no user data; storage is local, user-controlled, essential to the function the user requested |
| lgpd-dpo-encarregado | N/A | No processing by the developer; contact channel is GitHub issues, stated in `PRIVACY.md` |
| lgpd-ropa | N/A | No processing operations by a controller to register |
| lgpd-ripd | N/A | No high-risk processing; no sensitive data, no large scale, no profiling |
| lgpd-consent-schema | N/A | No consent-based collection; features are user-initiated and local |
| lgpd-dsar | N/A as a workflow | User already has direct access, export (CSV) and erasure (delete session/folder) on the device; no data held by the developer to answer requests about |
| lgpd-incident-response | N/A | No server or user database to breach; app vulnerabilities go through GitHub issues |
| lgpd-vendor-audit | N/A | No vendors process user data; GitHub only hosts code/releases and the optional footer link |
| lgpd-dpa | N/A | No operators |
| lgpd-international-transfer | N/A | No data leaves the device |
| lgpd-audit-logging | N/A | No multi-user system, no access to log |
| lgpd-encryption-keys | N/A | Local state file with study times; no credentials or sensitive data. OS account protections apply |
| lgpd-anonymization | N/A | No dataset held or shared |
| lgpd-retention-erasure | Done | Retention and erasure documented in `PRIVACY.md` and `.lgpd/data-map.md` |
| lgpd-eca-digital-minors | N/A | No account, no profiling, no ads, no content targeting minors; nothing collected from anyone |
| lgpd-legacy-retrofit | Done | Code search for network/tracking recorded in `.lgpd/STATUS.md` |

## Open items

- None required for the current local-only design.
- Optional future: code signing (SmartScreen) is a trust item, not LGPD.
- If sync/accounts/telemetry are ever added, redo this assessment before
  shipping, including legal basis, DPO/channel, ROPA and DSAR workflow.
