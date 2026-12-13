# LO6RS code coverage

![LO6RS line coverage](lo6rs.svg)

**[Download the highlighted LO6RS source browser](https://github.com/loren-osborn/lo6rs/actions/runs/49091001549/artifacts/16670699235)**

Sign in to GitHub if required, download and extract the ZIP, then open
`index.html` in a browser. Green lines were executed, red lines were not,
and neutral lines were not measured. No local server is needed.

| Metric | Coverage |
| --- | ---: |
| Source lines | 93.16% |
| Raw branch records | 8.87% |
| Non-throw branch records | 11.42% |

Source: [`c00835f16b6f`](https://github.com/loren-osborn/lo6rs/commit/c00835f16b6fd2b2af682fa19da0cfdb298b9773); [successful coverage run](https://github.com/loren-osborn/lo6rs/actions/runs/49091001549).
This line-only badge represents the latest published successful main-branch
coverage workload, not necessarily the current main revision. Artifacts expire
after 14 days; if the download has expired, rerun the coverage workflow on main.

Lines are merged across translation units. Non-throw branch records exclude
only explicit gcov throw edges, retaining unclassified records; neither branch
metric is unique source-level decision coverage. Uncompiled code is not measured.
