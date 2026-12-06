# Native overload resolution (B7)

Include `<ilcpl/overload.hpp>` or the umbrella `<ilcpl/ilcpl.hpp>`.
An overload set groups functions explicitly selected by the application. The
binding supplies one such set for an exposed name; native member lookup is
future work. No scripting SDK or LO6RS type descriptors are needed.

```cpp
#include <ilcpl/ilcpl.hpp>
#include <array>

int scale(int n) { return n * 2; }
double scale(double n) { return n * 2; }

int main() {
    using namespace ilcpl;
    CTypeCatalog types;
    const std::array candidates{
        COverloadCandidate{CFunction::bind<static_cast<int (*)(int)>(&scale)>(types)},
        COverloadCandidate{CFunction::bind<static_cast<double (*)(double)>(&scale)>(types)},
    };
    const std::array<BoundaryValue, 1> arguments{CNumber{56.0L, {}}};
    if (resolve_overload(candidates, arguments).m_error != InvocationError::AMBIGUOUS_OVERLOAD)
        return 1;
    const auto typed = cast_native<int>(arguments[0]);
    if (!typed)
        return 1;
    const std::array selected_arguments{*typed.m_value};
    const auto result = invoke_overload(candidates, selected_arguments);
    return result && result.m_resolution.selected() == 0 ? 0 : 1;
}
```

## Viability and comparison

- Each candidate is checked for arity and conversion of every supplied or
  required default argument. The existing B5 conversion policy is authoritative
  for representability and conversion eligibility. No registered function is
  executed during resolution.
- For each supplied argument, compare an ordered score: B5 conversion rank,
  integer-shaped string notation preference, narrowing penalty and distance
  from the preferred width. Lower is better. A meaningful width provided by
  the binding takes precedence over a conventional integer width (`sizeof(int)`);
  absent a floating-width preference, exact float/double conversions can tie.
  An equally ranked non-narrowing width is preferred to a narrowing one; among
  widths with the same penalty, the closer width wins. Equal-width signed and
  unsigned targets need not have a winner when the source has no signedness
  preference. The score compares widths across numerical categories after the
  primary rank; for example, an untyped exact integer-width match can beat a
  short conversion, while an equally ranked double can tie the int match.
- An integer-shaped numeric string prefers integer parsing over floating parsing;
  a real string overload still wins. The B5 grammar and policy remain unchanged.
- One viable candidate dominates another only when it is no worse for every
  supplied argument and strictly better for at least one. Select the unique
  undominated candidate; multiple undominated candidates mean ambiguity. No
  addition of scores, registration-order tie-break, preference for fewer default
  arguments, or preference based on return type is used.
- Untyped exact `56.0` is ambiguous between `int` and `double`, while `56.25`
  excludes `int` under the default tolerance. A binding that distinguishes
  integer and floating categories can communicate that preference. Exact
  floating conversions beat near-integer rounding. When both conversions lose
  information, the existing B5 rank order still applies (rounded before lossy),
  including when a `long double` value would require narrowing to `double`.
  These initial policies do not claim to reproduce all C++ overload rules.

## Defaults, casts and errors

`COverloadCandidate{function, trailing_defaults}` borrows a span of boundary
values corresponding to the last N parameters of the function. The span and
its values must remain valid and unchanged until the operation returns. More
defaults than parameters are invalid. Defaults are used only for omitted
trailing parameters; an explicitly supplied value is never replaced. C++
default expressions are not discoverable from a function pointer. Supply
already evaluated default values explicitly; named arguments and dynamic
default expressions are not supported yet.

`cast_native<T>(value)` performs a checked conversion and converts the result
back into a boundary value. Numeric results carry the exact native type,
category and width. `cast_native(type_id, value)` does the same for the initial
primitive types, so a binding can look up a registered type using `CTypeNames`
and pass its identity to the runtime overload. Unknown or unsupported types
return `ConversionError::INCOMPATIBLE`. A cast is not an instruction to ignore
conversion checks. The subsequent resolver can still consider valid conversions
from the explicitly typed value if the exact overload does not exist.

`COverloadResolution::selected()` returns a candidate index only on successful
unique resolution. `best_candidates` contains the undominated indices, including
all tied candidates on ambiguity. `rejected` records the first arity or conversion
failure per rejected candidate, with candidate index, argument index (if any)
and conversion error. The caller can format signatures from the original span.
An empty set or no viable candidate yields `no_viable_overload`; a tie yields
`ambiguous_overload`. `invoke_overload` returns both the resolution and the
ordinary `CInvocationResult`; only the selected function is called, and failure
of that call does not cause another candidate to be tried.

The optional PMR resource controls resolver storage, assembled default argument
storage and returned strings. It must outlive the results. The existing
floating text parser may allocate standard-library scratch storage. Assessment
and invocation can perform the same pure primitive conversion twice; no user
conversion functions execute during assessment. Allocation failures are not
promised to be recoverable in exception-disabled builds.

The initial scope remains B6's direct primitive parameter and return types.
Enum descriptors, object/reference arguments, member receivers, named argument
metadata, user-defined conversions and language-level proxies will be integrated
as later milestones require them. Duplicate parameter signatures in a supplied
candidate span are ambiguous rather than distinguished by their return types.

## Application-adapter candidates

`CAssessedCandidate` holds a caller-defined candidate index and scores for the
same supplied arguments, including the receiver if applicable. The adapter
checks arity/defaults and assesses its own transport. Pass the rows to
`rank_assessed_overloads` for the same Pareto comparison used by ILCPL's own
binders. Incompatible scores reject that candidate; unequal score counts are
rejected as wrong arity relative to the first row. Candidate indices are
returned unchanged; they should uniquely identify the adapter's candidates.
The function does not execute a candidate or assess semantic constraints.
Empty candidate sets fail, ties are ambiguous, and default arguments do not
supply extra ranking scores. The adapter must prepare and invoke only the
unique winner; a subsequent failure must not retry a losing candidate.
