# Open-data benchmark for StromaCount 0.6.0

**The direct tumor–stroma comparison agreed with the pathologist at 4,555 of 5,401 spots (84.34%).** The other two studies measure whether a tumor prediction falls inside a marked region. A region can contain several tissue types.

These are development results. We examined results from all three studies while refining 0.6.0. The 12 sections provide 25,391 sampled positions before exclusions. Positions within a section are correlated, and two whole slides come from one patient. These numbers do not estimate diagnostic performance in new patients.

[Per-section counts and metrics](../benchmarks/metrics.csv) · [Counts by reference class](../benchmarks/classes.csv) · [Recalculation script](../benchmarks/recount.py) · [Usage guide](usage.md)

Versions 0.6.1 and 0.6.2 use the same C scoring code and fitted tables as 0.6.0. The notebook uses the installed model and the default sampling grid. The measurements below refer to the original 0.6.0 evaluation.

## What was measured

Each prediction was compared at the center of a sampling disk. The program read unmarked H&E images. The reference colors, traced outlines and masks were joined to the predictions after scoring. Every eligible center, including hollow markers, contributes to the primary results.

| Reference | Eligible / sampled | TP | FN | FP | TN | Accuracy | Sensitivity | Specificity | Precision | Balanced accuracy |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Peng, tissue labels | 5,401 / 6,536 | 871 | 310 | 536 | 3,684 | 84.34% | 73.75% | 87.30% | 61.90% | 80.52% |
| Kim, two whole slides | 8,296 / 8,526 | 765 | 277 | 561 | 6,693 | 89.90% | 73.42% | 92.27% | 57.69% | 82.84% |
| Kim, second case from tiles | 4,420 / 4,425 | 535 | 274 | 816 | 2,795 | 75.34% | 66.13% | 77.40% | 39.60% | 71.77% |
| Moncada, regional outlines | 1,518 / 5,904 | 635 | 69 | 61 | 753 | 91.44% | 90.20% | 92.51% | 91.24% | 91.35% |

The positive prediction is a tumor candidate. TP and FN count detected and missed reference positives. FP and TN count positive and negative predictions at reference negatives. Accuracy is the fraction of eligible centers in agreement. Sensitivity is TP / (TP + FN), specificity is TN / (TN + FP), and precision is TP / (TP + FP). Balanced accuracy averages sensitivity and specificity. Counts are pooled within each row before calculating ratios. No overall average combines the three reference definitions.

## 1. Peng et al. — tissue labels at Visium spots

**Data.** Use [GEO GSE311783](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSE311783) and [Figures 5A and S4 of the paper](https://pmc.ncbi.nlm.nih.gov/articles/PMC12923980/). The reference is the dominant tissue type assigned by a gastrointestinal pathologist at each spatial transcriptomics spot. We digitized the published colored annotations. They are not pixel-level segmentation masks.

| GEO sample | Section | GEO sample | Section |
|---|---|---|---|
| [GSM9331988](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331988) | ST10708 | [GSM9331989](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331989) | ST10772 |
| [GSM9331990](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331990) | ST11588 | [GSM9331991](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331991) | ST11592 |
| [GSM9331992](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331992) | ST5068 | [GSM9331993](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331993) | ST5425 |
| [GSM9331994](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331994) | ST5473 | | |

1. Pair each unmarked high-resolution tissue PNG with the corresponding spot coordinates and scale factors. Use the published centers and spot diameter instead of generating a new grid.
2. Align the tissue silhouettes, then fit the panel-to-image transform using spot centers without their class colors. Match the legend colors around each center with a tolerance of 14 intensity levels per channel. Require consistent color support at the center and inside the disk, with displacement no larger than 55% of the radius.
3. Of 7,873 tissue positions, exclude 56 beyond the image, 41 at panel boundaries, 727 black markers and 513 unreadable or ambiguous positions. This leaves 6,536 interpretable labels.
4. Hold out one entire section at a time. Refit both 40-rule tables on the other six and score the held-out section. Repeat for all seven sections. The first table separates stroma from the remaining labels. The second flags tumor candidates resembling other non-stromal tissue. Neither table receives slide IDs, absolute positions or reference colors as predictive features.
5. Compare the 1,181 adenocarcinoma and 4,220 stroma spots directly. Preserve the other 1,135 labels for the separate error analysis below.

The installed package uses tables fitted on all seven sections. Running the public function on a training image uses those tables and a generated grid. It cannot reproduce the held-out experiment by itself.

### Why the other tissues matter

Among the 1,135 remaining labels, 1,004 received a tumor candidate, including 643 of 680 acinar spots. With all interpretable tissue types counted, only 871 of 2,411 tumor candidates agreed with adenocarcinoma (36.13% precision). Regions containing normal pancreatic tissue are a major failure mode.

In the two-class comparison, the **Screened only** filter kept 3,580 of 5,401 spots (66.28%). Of the retained spots, 3,351 agreed with the reference (93.60%). But only 421 of the original 1,181 tumor spots were retained and correctly called (35.65%). Reporting the filtered accuracy alone would obscure these misses.

## 2. Kim et al. — pathologist-reviewed PDAC regions

**Data.** The [authors' repository](https://github.com/moksu27/PDAC_pathological_image_segmentation) links the CPTAC-PDAC data and [QuPath export script](https://github.com/moksu27/PDAC_pathological_image_segmentation/blob/1b676276db91c9c03922b310d6dc56e00ab05059/QuPath_WSI_to_Patch.groovy). Two specialist pathologists cross-checked the tumor annotations. The binary masks identify PDAC and the area outside it. Outside PDAC does not imply histologically verified stroma.

1. Use the complete non-overlapping test and validation splits, excluding overlapping training patches. The two test slides C3L-00017-22 and C3L-00017-23 are from one patient and contribute 584 and 618 paired image patches and masks. Validation section C3L-00819-22 comes from another patient and contributes 630 pairs.
2. Run `create_dots` on each original test SVS with the default arguments. The selected image levels were L3 and L2, yielding approximately 3.95 µm per analysis pixel after downsampling. For the second case the archive provided tiles. Place them at the exported coordinates and average 6 × 6 source pixels per output pixel to obtain a 3 µm/pixel mosaic. Pass `mpp=3.0` for that image.
3. Transform each center back to the original slide and then into the matching 512 × 512 QuPath mask, accounting for the 518-pixel source footprint. Score the original mask label at the center. Exclude missing reference coverage (230 centers on the two SVS files and five on the mosaic). Do not remove boundary points from the primary analysis.
4. Check the alignment using the mean green intensity of matching unmarked image regions against a one-tile displacement. Verify the binary labels independently from the original mask pixels. The colored display overlay is for visual inspection.

The unmodified 0.5.0 release was evaluated before the rules were revised. It detected 9 of 1,042 PDAC centers with 20 false positives on the two SVS inputs. At the same centers, 0.6.0 detected 765 with 561 false positives. On the second case, sensitivity rose from 5.07% to 66.13%, while accuracy fell from 81.45% to 75.34%. This is a point-to-region comparison. The paper's pixel segmentation metrics are not directly comparable.

## 3. Moncada et al. — cancer-rich compartments

**Data.** Use [GEO GSE111672](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSE111672), specifically [PDAC-A, GSM3036911](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM3036911) and [PDAC-B, GSM3405534](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM3405534). The reference came from the pathologist's histology outlines in [Figure 2a–b](https://www.nature.com/articles/s41587-019-0392-8/figures/2). We traced those outlines manually. The original pathologists did not independently verify the transferred contours.

1. Align the published panels with the unmarked ST1 H&E JPEGs using grayscale image features and an affine transform. Account for rotation and mirroring. Use each 1 mm scale bar to calibrate the corresponding field, then resample to 3 µm per pixel.
2. Generate predictions with `mpp=3.0`, a nominal 55 µm sampling diameter and 100 µm pitch. Keep only points in a traced compartment at least 50 µm from its boundary.
3. Count cancer-rich regions as positive. Explicitly outlined normal pancreas, duct epithelium and interstitium count as negative. Unassigned tissue is excluded. A cancer-rich region can contain desmoplastic stroma, so this comparison cannot establish cell or tissue identity.

The algorithm marked 536 of 584 positive centers in A and 99 of 120 in B. Four of 185 duct epithelium points and 45 of 200 normal pancreas points were called tumor. All four duct errors were flagged for review.

## Recheck the reported numbers

From the GitHub checkout, run `python benchmarks/recount.py`. The script sums the per-section confusion counts and checks the pooled metrics, including filter coverage. It does not download clinical images, repeat manual annotation transfer or refit the model. The repository includes aggregate counts only. Obtain the original inputs from the cited sources under their respective access terms.

Each of the five Kim and Moncada inputs was processed three times with the same installed local build. Output bytes were identical across repetitions. Median elapsed times, including decoding, prediction and HTML writing, were 1.92 s and 3.40 s for the two SVS inputs, 3.59 s for the reconstructed case, and 3.14 s and 1.12 s for Moncada A and B. These timings are specific to the development computer.

## References and attribution

If you reuse these results, identify **StromaCount 0.6.0**, specify the reference definition and any review filter, and cite each study whose data you used. The results above were calculated for StromaCount and were not reported by the original study authors.

1. Peng XL, Kharitonova EV, Xu Y, et al. [DeCAF defines clinical fibroblast subtypes and multidimensional tumor-stroma crosstalk shaping prognosis and immunotherapy response](https://doi.org/10.1016/j.xcrm.2026.102611). *Cell Reports Medicine*. 2026, 7(2), 102611. Data accession **GSE311783**.
2. Kim J, Bae S, Yoon S-M, Jeong S. [Roadmap for providing and leveraging annotated data by cytologists in the PDAC domain as open data: support for AI-based pathology image analysis development and data utilization strategies](https://doi.org/10.3389/fonc.2024.1346237). *Frontiers in Oncology*. 2024, 14, 1346237. [Data and code](https://github.com/moksu27/PDAC_pathological_image_segmentation).
3. Moncada R, Barkley D, Wagner F, et al. [Integrating microarray-based spatial transcriptomics and single-cell RNA-seq reveals tissue architecture in pancreatic ductal adenocarcinomas](https://doi.org/10.1038/s41587-019-0392-8). *Nature Biotechnology*. 2020, 38, 333–342. Data accession **GSE111672**.
