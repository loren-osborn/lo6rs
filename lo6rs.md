# LO6RS code coverage

![LO6RS coverage](lo6rs.svg)

**[Download the highlighted LO6RS source browser](https://github.com/loren-osborn/lo6rs/actions/runs/47933823408/artifacts/16114863586)**

Sign in to GitHub if required, download and extract the ZIP, then open
`index.html` in a browser. Green lines were executed, red lines were not,
and neutral lines were not measured. No local server is needed.

| Metric | Coverage |
| --- | ---: |
| Source lines | 91.89% |
| Raw branch records | 8.11% |
| Non-throw branch records | 10.44% |

Source: [`c1bad77998c9`](https://github.com/loren-osborn/lo6rs/commit/c1bad77998c95851874a71c1aed22846f0dd075d); [successful coverage run](https://github.com/loren-osborn/lo6rs/actions/runs/47933823408).
This badge represents the latest published successful main-branch coverage
workload, not necessarily the current main revision. Artifacts expire after
14 days; if the download has expired, rerun the coverage workflow on main.

Lines are merged across translation units. Non-throw branch records exclude
only explicit gcov throw edges, retaining unclassified records; neither branch
metric is unique source-level decision coverage. Uncompiled code is not measured.
