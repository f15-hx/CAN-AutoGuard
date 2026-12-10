#!/usr/bin/env python3
"""
Owner: M2 | Detection rate, false positives, latency

Runs every attack scenario several times through the REST API (docs/api_contract.md) and prints the
test matrix from docs/attack_scenarios.md. Works against tools/mock_server.py and the real C++ backend.
Only the Python standard library is used.

How it measures:
  * POST /api/attack/start, then polls GET /api/attack/runs until the run is no longer "running".
  * The run's "result" gives: detected, latencyMs (first alert minus attack start), alertCount, falsePositives.
  * False positives on normal traffic: clears the alerts, switches to live mode (normal traffic) and counts
    alerts for --baseline seconds.
  * Success criteria (attack_scenarios.md): spoofing <= 100 ms, replay <= 200 ms, flood <= 50 ms,
    fuzzing = every attack detected.

Usage:
    python tools/mock_server.py --speed 5            # in another terminal (faster = shorter test)
    python tools/evaluate.py                         # 3 runs per scenario
    python tools/evaluate.py --runs 5 --baseline 20 --out docs/test_results.md
    python tools/evaluate.py --scenarios spoofing flood --url http://localhost:8080

Exit code: 0 if every criterion is met, 1 otherwise (usable in a script).
"""
import argparse
import json
import statistics
import sys
import time
import urllib.error
import urllib.request

SCENARIOS = ["spoofing", "replay", "flood", "fuzzing"]
CRITERIA_MS = {"spoofing": 100, "replay": 200, "flood": 50, "fuzzing": None}


class Api:
    def __init__(self, base):
        self.base = base.rstrip("/")

    def call(self, method, path, body=None):
        data = None if body is None else json.dumps(body).encode()
        req = urllib.request.Request(self.base + path, data=data, method=method,
                                     headers={"Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(req, timeout=15) as resp:
                return json.loads(resp.read() or "null")
        except urllib.error.HTTPError as e:
            try:
                msg = json.loads(e.read())["error"]["message"]
            except Exception:
                msg = e.reason
            raise RuntimeError(f"{method} {path} -> {e.code}: {msg}")
        except urllib.error.URLError as e:
            raise RuntimeError(f"cannot reach the backend at {self.base}: {e.reason}")


def run_attack(api, scenario, timeout):
    """Start one run and wait for it to finish. Returns the AttackRun dict."""
    run = api.call("POST", "/api/attack/start", {"scenario": scenario})
    run_id, deadline = run["runId"], time.time() + timeout
    while time.time() < deadline:
        time.sleep(0.5)
        runs = api.call("GET", "/api/attack/runs")["items"]
        cur = next((r for r in runs if r["runId"] == run_id), None)
        if cur and cur["state"] != "running":
            return cur
    try:
        api.call("POST", "/api/attack/stop")
    except RuntimeError:
        pass
    raise RuntimeError(f"{scenario}: run {run_id} did not finish within {timeout} s")


def measure_false_positives(api, seconds):
    api.call("POST", "/api/alerts/clear")
    api.call("PUT", "/api/mode", {"mode": "live"})
    time.sleep(seconds)
    return api.call("GET", "/api/alerts?limit=1")["total"]


def evaluate(api, scenarios, runs, timeout):
    rows = {}
    for sc in scenarios:
        results = []
        for i in range(runs):
            print(f"  {sc}: run {i + 1}/{runs} ...", flush=True)
            run = run_attack(api, sc, timeout)
            res = run.get("result") or {}
            results.append({"state": run["state"], **res})
            time.sleep(1)
        detected = [r for r in results if r.get("detected")]
        latencies = [r["latencyMs"] for r in detected if r.get("latencyMs") is not None]
        rows[sc] = {
            "runs": len(results),
            "detected": len(detected),
            "missed": len(results) - len(detected),
            "median_ms": statistics.median(latencies) if latencies else None,
            "false_pos": sum(r.get("falsePositives", 0) for r in results),
        }
    return rows


def fmt(v):
    return "-" if v is None else (f"{v:.1f}" if isinstance(v, float) else str(v))


def build_report(rows, baseline_fp, baseline_s):
    lines = [
        "| Scenario | Runs | Detected | Missed | Median latency (ms) | False positives | Criterion |",
        "|---|---|---|---|---|---|---|",
    ]
    ok = True
    for sc, r in rows.items():
        limit = CRITERIA_MS[sc]
        if limit is None:
            passed = r["missed"] == 0
            crit = "all detected"
        else:
            passed = r["missed"] == 0 and r["median_ms"] is not None and r["median_ms"] <= limit
            crit = f"median <= {limit} ms"
        ok &= passed
        lines.append(f"| {sc} | {r['runs']} | {r['detected']} | {r['missed']} | {fmt(r['median_ms'])} "
                     f"| {r['false_pos']} | {crit}: {'PASS' if passed else 'FAIL'} |")
    if baseline_fp is not None:
        passed = baseline_fp == 0
        ok &= passed
        lines.append(f"| normal traffic ({baseline_s} s) | - | - | - | - | {baseline_fp} "
                     f"| no alerts: {'PASS' if passed else 'FAIL'} |")
    return "\n".join(lines), ok


def main():
    ap = argparse.ArgumentParser(description="Evaluate detection rate, latency and false positives")
    ap.add_argument("--url", default="http://127.0.0.1:8080", help="backend base URL")
    ap.add_argument("--runs", type=int, default=3, help="runs per scenario")
    ap.add_argument("--scenarios", nargs="+", choices=SCENARIOS, default=SCENARIOS)
    ap.add_argument("--baseline", type=int, default=10, help="seconds of normal traffic for false positives (0 = skip)")
    ap.add_argument("--timeout", type=int, default=120, help="max seconds to wait for one run")
    ap.add_argument("--out", help="also write the table to this markdown file")
    args = ap.parse_args()
    if args.runs < 1:
        ap.error("--runs must be at least 1")

    api = Api(args.url)
    try:
        api.call("GET", "/api/health")
        print(f"Evaluating {args.url}: {args.runs} run(s) per scenario")
        rows = evaluate(api, args.scenarios, args.runs, args.timeout)
        baseline_fp = None
        if args.baseline > 0:
            print(f"  normal traffic: watching {args.baseline} s ...", flush=True)
            baseline_fp = measure_false_positives(api, args.baseline)
    except RuntimeError as e:
        sys.exit(f"error: {e}")

    table, ok = build_report(rows, baseline_fp, args.baseline)
    print("\n" + table + "\n")
    print("RESULT:", "all criteria met" if ok else "some criteria NOT met")
    if args.out:
        with open(args.out, "w", encoding="utf-8") as fh:
            fh.write("# Test results\n\n" + table + "\n")
        print(f"table written to {args.out}")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()