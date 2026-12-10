# LO6RS code coverage

![LO6RS coverage](lo6rs.svg)

**[Download the highlighted LO6RS source browser](https://github.com/loren-osborn/lo6rs/actions/runs/48611940694/artifacts/16446071707)**

Sign in to GitHub if required, download and extract the ZIP, then open
`index.html` in a browser. Green lines were executed, red lines were not,
and neutral lines were not measured. No local server is needed.

| Metric | Coverage |
| --- | ---: |
| Source lines | 92.99% |
| Raw branch records | 8.87% |
| Non-throw branch records | 11.40% |

Source: [`684d0a2df764`](https://github.com/loren-osborn/lo6rs/commit/684d0a2df764f3164387606e9a30e09aa968de13); [successful coverage run](https://github.com/loren-osborn/lo6rs/actions/runs/48611940694).
This badge represents the latest published successful main-branch coverage
workload, not necessarily the current main revision. Artifacts expire after
14 days; if the download has expired, rerun the coverage workflow on main.

Lines are merged across translation units. Non-throw branch records exclude
only explicit gcov throw edges, retaining unclassified records; neither branch
metric is unique source-level decision coverage. Uncompiled code is not measured.
