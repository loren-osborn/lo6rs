# LO6RS code coverage

![LO6RS coverage](lo6rs.svg)

**[Download the highlighted LO6RS source browser](https://github.com/loren-osborn/lo6rs/actions/runs/48673527410/artifacts/16474130826)**

Sign in to GitHub if required, download and extract the ZIP, then open
`index.html` in a browser. Green lines were executed, red lines were not,
and neutral lines were not measured. No local server is needed.

| Metric | Coverage |
| --- | ---: |
| Source lines | 93.03% |
| Raw branch records | 8.91% |
| Non-throw branch records | 11.46% |

Source: [`d337805793a8`](https://github.com/loren-osborn/lo6rs/commit/d337805793a88a8ce6e344ade69ec6f31a81d97d); [successful coverage run](https://github.com/loren-osborn/lo6rs/actions/runs/48673527410).
This badge represents the latest published successful main-branch coverage
workload, not necessarily the current main revision. Artifacts expire after
14 days; if the download has expired, rerun the coverage workflow on main.

Lines are merged across translation units. Non-throw branch records exclude
only explicit gcov throw edges, retaining unclassified records; neither branch
metric is unique source-level decision coverage. Uncompiled code is not measured.
