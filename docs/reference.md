# Generated API reference

This page is the GitHub-browsable entry point for the generated reference
documentation. Read it when you need the exact declarations, template
parameters, macro contracts, or source location for an interface.

## Contents

- [Generated HTML reference](../build/doxygen/html/index.html) (after running
  `make doxygen`; local browsing)
- [Public header map](index.md#public-header-map) (stable source-tree links)
- [Source layout and responsibilities](development/source-layout.md)

The repository does not check in the generated HTML tree: GitHub's ordinary
file browser cannot render it as a navigable site, and machine-specific
generated output creates unnecessary churn. The checked-in source headers and
this stable navigation page remain useful on GitHub; the Doxygen output is a
reproducible local artifact.

## Regenerate

From the repository root:

```sh
make doxygen
# or: cmake --build build --target doxygen
```

Doxygen is optional and is not required to build, test, format, install, or
consume LO6RS. If it is unavailable, the target exits with an actionable
installation diagnostic. The target writes only to the selected build tree.
