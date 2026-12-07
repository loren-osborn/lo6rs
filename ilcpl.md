# ILCPL code coverage

![ILCPL coverage](ilcpl.svg)

**[Download the highlighted ILCPL source browser](https://github.com/loren-osborn/lo6rs/actions/runs/47768901369/artifacts/16039754651)**

Sign in to GitHub if required, download and extract the ZIP, then open
`index.html` in a browser. Green lines were executed, red lines were not,
and neutral lines were not measured. No local server is needed.

| Metric | Coverage |
| --- | ---: |
| Source lines | 93.14% |
| Raw branch records | 7.51% |
| Non-throw branch records | 8.01% |

Source: [`01bc1492ddac`](https://github.com/loren-osborn/lo6rs/commit/01bc1492ddac4f6fbe678468ebdc10088ff940fb); [successful coverage run](https://github.com/loren-osborn/lo6rs/actions/runs/47768901369).
This badge represents the latest published successful main-branch coverage
workload, not necessarily the current main revision. Artifacts expire after
14 days; if the download has expired, rerun the coverage workflow on main.

Lines are merged across translation units. Non-throw branch records exclude
only explicit gcov throw edges, retaining unclassified records; neither branch
metric is unique source-level decision coverage. Uncompiled code is not measured.
