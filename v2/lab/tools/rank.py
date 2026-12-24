#!/usr/bin/env python3
"""Adds up the three judges' scores and writes ideas/ranking.json, best first.

Each judge's score for an idea is the average of useful, delight, linked,
original and feasible, with month counted twice. The three are then averaged.
"""
import json
import pathlib

here = pathlib.Path(__file__).resolve().parent.parent / "ideas"
ideas = {i["n"]: i for i in json.load(open(here / "merged.json"))}
keys = ["useful", "delight", "linked", "original", "feasible", "month"]
weight = {"month": 2}
total = sum(weight.get(k, 1) for k in keys)
judges = []
for j in (1, 2, 3):
    rows = {r["n"]: r for r in json.load(open(here / f"judge-{j}.json"))}
    assert sorted(rows) == sorted(ideas), f"judge {j} missed {set(ideas) ^ set(rows)}"
    for r in rows.values():
        assert all(1 <= r[k] <= 10 for k in keys), r
    judges.append(rows)

ranked = []
for n, idea in ideas.items():
    each = [sum(r[n][k] * weight.get(k, 1) for k in keys) / total for r in judges]
    ranked.append({
        "n": n, "name": idea["name"], "category": idea["category"], "ids": idea["ids"], "pitch": idea["pitch"],
        "build_size": idea["build_size"], "score": round(sum(each) / 3, 2), "judges": [round(e, 2) for e in each],
        **{k: round(sum(r[n][k] for r in judges) / 3, 1) for k in keys},
        "not_ours": [r[n]["not_ours"] for r in judges if r[n].get("not_ours")],
        "why": [r[n]["why"] for r in judges],
    })
ranked.sort(key=lambda r: -r["score"])
for place, r in enumerate(ranked, 1):
    r["place"] = place
json.dump(ranked, open(here / "ranking.json", "w"), indent=1, ensure_ascii=False)
for r in ranked:
    flag = "  NOT OURS? " + "; ".join(r["not_ours"]) if r["not_ours"] else ""
    print(f'{r["place"]:2} {r["score"]:.2f} {r["judges"]} n{r["n"]:<2} {r["name"][:30]:30} {r["category"]:14} {r["build_size"]} feas {r["feasible"]} month {r["month"]}{flag}')
