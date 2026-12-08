# ILCPL code coverage

![ILCPL coverage](ilcpl.svg)

**[Download the highlighted ILCPL source browser](https://github.com/loren-osborn/lo6rs/actions/runs/48171283433/artifacts/16228088590)**

Sign in to GitHub if required, download and extract the ZIP, then open
`index.html` in a browser. Green lines were executed, red lines were not,
and neutral lines were not measured. No local server is needed.

| Metric | Coverage |
| --- | ---: |
| Source lines | 93.91% |
| Raw branch records | 6.74% |
| Non-throw branch records | 7.20% |

Source: [`2ab1e3b16f56`](https://github.com/loren-osborn/lo6rs/commit/2ab1e3b16f56e58d908fa0e66773dfe9110bbffd); [successful coverage run](https://github.com/loren-osborn/lo6rs/actions/runs/48171283433).
This badge represents the latest published successful main-branch coverage
workload, not necessarily the current main revision. Artifacts expire after
14 days; if the download has expired, rerun the coverage workflow on main.

Lines are merged across translation units. Non-throw branch records exclude
only explicit gcov throw edges, retaining unclassified records; neither branch
metric is unique source-level decision coverage. Uncompiled code is not measured.
