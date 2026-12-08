# LO6RS code coverage

![LO6RS coverage](lo6rs.svg)

**[Download the highlighted LO6RS source browser](https://github.com/loren-osborn/lo6rs/actions/runs/48139540825/artifacts/16211131688)**

Sign in to GitHub if required, download and extract the ZIP, then open
`index.html` in a browser. Green lines were executed, red lines were not,
and neutral lines were not measured. No local server is needed.

| Metric | Coverage |
| --- | ---: |
| Source lines | 92.38% |
| Raw branch records | 8.74% |
| Non-throw branch records | 11.24% |

Source: [`f41444b5d0f8`](https://github.com/loren-osborn/lo6rs/commit/f41444b5d0f817163cc22ed2658c8e3734d00688); [successful coverage run](https://github.com/loren-osborn/lo6rs/actions/runs/48139540825).
This badge represents the latest published successful main-branch coverage
workload, not necessarily the current main revision. Artifacts expire after
14 days; if the download has expired, rerun the coverage workflow on main.

Lines are merged across translation units. Non-throw branch records exclude
only explicit gcov throw edges, retaining unclassified records; neither branch
metric is unique source-level decision coverage. Uncompiled code is not measured.
