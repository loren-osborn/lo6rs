# Pre-alpha API evolution and historical-format qualification

**Owner decision, December 11, 2026.** This supersedes earlier blanket
source-compatibility and frozen-unreleased-format language. LO6RS has not
had an alpha release. The initial public release target remains 0.1.0.

## API and implementation evolution

- Prefer clear, coherent interfaces and implementations over preserving
  obsolete source APIs. Remove forwarding overloads, aliases and transitional
  headers rather than carrying them indefinitely. A compile-time break is
  acceptable when it makes a meaningful improvement; provide a short migration
  mapping and update the in-repository application, tests and complete examples.
- Avoid silent behavior changes. Audit overload resolution, implicit conversions,
  default arguments, selection precedence and error contracts. If migration
  cannot be detected at compile time, explain the behavior change separately,
  supply a deliberately failing test or explicit rejection where practical, and
  do not describe it as a purely mechanical rename.
- Rebuild consumers against a clean, consistent version of the headers. Do not
  promise binary ABI compatibility or rely on stale installed headers. The
  migration note is sufficient for source-only breaks; no obsolete alias is
  required. Keep ordinary purposeful overloads and generic extension points.

## Format support is distinct from source compatibility

| Representation | Responsibility |
|---|---|
| Current native LO6RS conventions | Provide useful default Text, Binary and Wire operations, subject to the agreed engineering requirements. Their unreleased encodings can evolve. |
| Native LO6RS formats actually released with the library | Maintain compatibility according to actual release commitments; no hypothetical release imposes a constraint today. |
| Superseded unreleased native or example formats | Keep as independent qualification cases when they provide meaningful coverage of expressive power, preservation, boundaries, validation or reconstruction. No dedicated installed codec, default selector, API or fixture is owed merely because it previously existed. |
| Released external application formats | An application owns the exact historical schemas, title/version policies, codec compositions and fixtures. LO6RS supplies reusable, independently testable mechanisms; the core does not automatically recognize or select external title formats. |

An old format is useful **evidence**, not an eternal compatibility promise.
Prefer expressing a retained test format with the current generic machinery;
if that is not possible, identify the missing general capability and qualify
it independently. Example/test-only codecs may be retained while that work is
pending. Retire a redundant fixture or dedicated implementation with an
explicit rationale and adequate remaining regression coverage; do not rewrite
independent expected bytes just to conceal a regression. Keep historical
fixture generators tied to their actual historical source revision.

Distinguish obsolete source-compatibility shims from **application-selected
compatibility descriptions**. The latter are real library functionality:
applications must be able to specify exclusive effective definitions,
property projections, alternate representations and evidence requirements.
Do not remove this general capability, silently fall back to native definitions,
or weaken metadata, identity, transactional or resource-limit guarantees as
part of the cleanup. No private application format descriptions belong in the
core or its public docs.

## Review and migration workflow

1. Identify the actual purpose and consumers of each old interface or format.
2. Remove obsolete source spellings; verify representative old calls fail to
   compile and new calls retain their intended contracts.
3. For old physical formats, retain meaningful qualification independent of
   core defaults; move application-specific adapters into examples or consumer
   code, or express them through current components.
4. Update the [migration note](../pre-alpha-migration.md), public guides and
   roadmap; requalify relevant current and retained historical tests. Do not
   claim a complete external matrix or release readiness from focused runs.

The [documentation and comprehensibility review](documentation-review.md)
remains active. This decision is not permission to resume feature development
or to discard the original project goals.
