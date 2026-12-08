# LO6RS code coverage

![LO6RS coverage](lo6rs.svg)

**[Download the highlighted LO6RS source browser](https://github.com/loren-osborn/lo6rs/actions/runs/47987729942/artifacts/16137579823)**

Sign in to GitHub if required, download and extract the ZIP, then open
`index.html` in a browser. Green lines were executed, red lines were not,
and neutral lines were not measured. No local server is needed.

| Metric | Coverage |
| --- | ---: |
| Source lines | 92.29% |
| Raw branch records | 8.54% |
| Non-throw branch records | 10.99% |

Source: [`860a526ca68d`](https://github.com/loren-osborn/lo6rs/commit/860a526ca68d49b7c8e42afcdb0d9afbabb9c2d7); [successful coverage run](https://github.com/loren-osborn/lo6rs/actions/runs/47987729942).
This badge represents the latest published successful main-branch coverage
workload, not necessarily the current main revision. Artifacts expire after
14 days; if the download has expired, rerun the coverage workflow on main.

Lines are merged across translation units. Non-throw branch records exclude
only explicit gcov throw edges, retaining unclassified records; neither branch
metric is unique source-level decision coverage. Uncompiled code is not measured.
