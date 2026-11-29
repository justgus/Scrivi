# Inkwyn — Revision 0.4 Developer Handoff
**27 November 2026**

Four supporting destinations: The Keep, The Hall, The Arcade, The Trunk. Design discussion closed, production of this revision authorized. This is a design handoff, not a claim of completed implementation.

## Start here

1. [Controlling Design Architecture Specification](specification/Inkwyn_Design_Architecture_Specification.md) — final requirements for all four destinations; supersedes conflicting historical design proposals.
2. [Shared Interface Architecture](specification/Shared_Interface_Architecture.md) — reusable responsibilities, state, coordinate spaces, lifecycle, performance/accessibility.
3. [Interaction Specifications](specification/Interaction_Specifications.md) — navigation, commands, gestures, transaction boundaries and literary transitions.
4. [Decision Register](registers/Decision_Register.md) — approvals, supersessions, conditional/deferred features and unresolved details.
5. [Developer Tunable Register](registers/Developer_Tunables.md) — approved numeric defaults, settings and calibration catalogue.
6. [Acceptance Criteria](verification/Acceptance_Criteria.md) — future observable application checks, not passed tests.
7. [Implementation Roadmap](Implementation_Roadmap.md) — dependency-ordered vertical slices.
8. [Study Archive](studies/index.html) — open locally in a browser; source in `studies/source/`. Prior archive in `historical/revision-0.3/`.
9. [Source and Study Register](sources/Source_and_Study_Register.md) — source provenance, recovered vs transcribed/reconstructed studies, missing originals and explicit archival limitations. [Later Decision Evidence](sources/Later_Decision_Evidence.md) is a decision ledger, not a complete transcript.

## Scope and archive integrity

The existing Manuscript View, UUID implementation, package identity, storage/backend contracts are excluded. No source files or Development Pages were modified. No production implementation or repository was tested. See acceptance/decision registers for outstanding development validations. Final artistic fidelity remains subject to production review, especially Weave crossing shadows and botanical detail.

The earlier 0.3 archive was extracted unchanged and every entry in its original checksum manifest verified. It contains the original six supplied LogGPT exports, historical specifications, artwork, 13 standalone study reconstructions, source files and 59 exported visual-source excerpts. The available exports stop before the later design gates; the missing intermediate original source and complete current transcript were not recovered. The new archive includes the original later generated botanical PNG, five transcribed canvas studies and five later SVG/HTML study reconstructions (one separate celestial study and four on a combined page). Original late runtime state and all explanatory visual markup are not claimed preserved. Do not treat reconstructed studies or decision ledger as exact raw transcript. The full updated transcript would close this archival gap. See source register for the detailed inventory.

`SHA256SUMS.txt` lists all packaged files excluding itself. On a Unix-like system, run `sha256sum -c SHA256SUMS.txt` from this directory (on macOS, `shasum -a 256 -c SHA256SUMS.txt`). Archive test and browser smoke-check evidence in `verification/`. Keep the archive private: original conversation exports may contain proprietary project information.
