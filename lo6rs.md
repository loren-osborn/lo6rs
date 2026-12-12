# LO6RS code coverage

![LO6RS coverage](lo6rs.svg)

**[Download the highlighted LO6RS source browser](https://github.com/loren-osborn/lo6rs/actions/runs/48947231793/artifacts/16608457819)**

Sign in to GitHub if required, download and extract the ZIP, then open
`index.html` in a browser. Green lines were executed, red lines were not,
and neutral lines were not measured. No local server is needed.

| Metric | Coverage |
| --- | ---: |
| Source lines | 93.14% |
| Raw branch records | 9.07% |
| Non-throw branch records | 11.65% |

Source: [`982fd355caf8`](https://github.com/loren-osborn/lo6rs/commit/982fd355caf81dfee32b80103ae7b19cf27ce10e); [successful coverage run](https://github.com/loren-osborn/lo6rs/actions/runs/48947231793).
This badge represents the latest published successful main-branch coverage
workload, not necessarily the current main revision. Artifacts expire after
14 days; if the download has expired, rerun the coverage workflow on main.

Lines are merged across translation units. Non-throw branch records exclude
only explicit gcov throw edges, retaining unclassified records; neither branch
metric is unique source-level decision coverage. Uncompiled code is not measured.
