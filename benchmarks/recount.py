"""Recompute published totals from per-section counts. No slide downloads."""
from pathlib import Path
import csv
import math

def ratio(a, b):
    return a / b if b else None

def main():
    with Path(__file__).with_name("metrics.csv").open(encoding="utf-8") as f:
        rows = {(r["section"], r["subset"]): r for r in csv.DictReader(f)}
    groups = {
        "Peng": [name for name, side in rows if name.startswith("ST") and side == "All"],
        "Kim SVS": ["C3L-00017-22", "C3L-00017-23"],
        "Kim tiles": ["C3L-00819-22-tiles"],
        "Moncada": ["PDAC-A", "PDAC-B"],
    }
    if len(groups["Peng"]) != 7:
        raise ValueError("Missing Peng sections")
    for group, sections in groups.items():
        for subset in ["All", "Screened", "0.5 binary" if group == "Peng" else "0.5 tumor"]:
            blocks = [rows[k, subset] for k in sections]
            expected = rows[group, subset]
            def total(key):
                value = sum(int(r[key]) for r in blocks)
                if value != int(expected[key]):
                    raise ValueError((group, subset, key))
                return value
            tp, fn, fp, tn = map(total, ("tp", "fn", "fp", "tn"))
            n = tp + fn + fp + tn
            if n != total("n"):
                raise ValueError("Confusion counts do not sum to scored centers")
            positives = sum(int(rows[k,"All"]["tp"]) + int(rows[k,"All"]["fn"]) for k in sections)
            recall = ratio(tp, tp+fn)
            specificity = ratio(tn, tn+fp)
            scores = dict(accuracy=ratio(tp+tn,n), sensitivity=recall, specificity=specificity,
                          precision=ratio(tp,tp+fp), f1=ratio(2*tp,2*tp+fp+fn),
                          balanced_accuracy=(recall+specificity)/2,
                          coverage=ratio(n,total("eligible")), tumors_detected_of_all=ratio(tp,positives))
            for key, value in scores.items():
                if not math.isclose(value, float(expected[key]), abs_tol=1e-12):
                    raise ValueError((group,subset,key))
            print(f"{group:10} {subset:11} n={n:4} accuracy={scores['accuracy']:.2%} "
                  f"sensitivity={recall:.2%} precision={scores['precision']:.2%} "
                  f"coverage={scores['coverage']:.2%}")

if __name__ == "__main__":
    main()
