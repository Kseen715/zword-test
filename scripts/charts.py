"""Seaborn charts for the README, from the measurement files in out/.

Two series throughout, one colour each, colourblind-safe (Okabe-Ito blue
and orange): Ghidra is blue, zword is orange, so colour follows the tool.
"""

import re
from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd
import seaborn as sns

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / "assets"
TOOL_COLOR = {"Ghidra": "#0173B2", "zword": "#DE8F05"}
X86 = ["c.elf", "c.exe", "cpp.elf", "cpp.exe", "rust.elf", "rust.exe",
       "obf.elf", "obf.exe"]  # fmt: skip


def setup() -> None:
    sns.set_theme(style="whitegrid", context="talk")
    plt.rcParams["svg.fonttype"] = "none"


def timing() -> pd.DataFrame:
    rows = []
    for tool in ("ghidra", "zword"):
        for path in sorted((ROOT / "out" / tool).glob("*.time")):
            text = path.read_text()
            wall = re.search(r"wall clock.*?(\d+):([\d.]+)", text)
            rss = re.search(r"Maximum resident set size.*?(\d+)", text)
            seconds = int(wall[1]) * 60 + float(wall[2])
            rows.append({
                "binary": path.stem,
                "tool": "Ghidra" if tool == "ghidra" else "zword",
                "seconds": seconds,
                "memory_mib": int(rss[1]) / 1024,
            })  # fmt: skip
    return pd.DataFrame(rows)


def discovery() -> pd.DataFrame:
    rows = []
    for line in (ROOT / "out/discovery.txt").read_text().splitlines():
        m = re.match(r"(\S+) (ghidra|zword) \d+/\d+ \((\d+)%\)", line)
        arch = "x86-64"
        if m:
            rows.append(_disc_row(m[1], m[2], int(m[3]), arch))
    for line in (ROOT / "out/arm.txt").read_text().splitlines():
        m = re.match(r"(\S+)\s+(\S+)\s+(ghidra|zword)\s+\d+/\d+ \((\d+)%\)",
                     line)  # fmt: skip
        if m:
            rows.append(_disc_row(m[1], m[3], int(m[4]), m[2]))
    return pd.DataFrame(rows)


def _disc_row(binary: str, tool: str, pct: int, arch: str) -> dict:
    return {
        "binary": binary,
        "tool": "Ghidra" if tool == "ghidra" else "zword",
        "found": pct,
        "arch": arch,
    }


def gotos() -> pd.DataFrame:
    rows = []
    for line in (ROOT / "out/metrics.txt").read_text().splitlines():
        m = re.match(r"(\S+)\s+(ghidra|zword).*gotos (\d+)", line)
        if m:
            rows.append({
                "binary": m[1],
                "tool": "Ghidra" if m[2] == "ghidra" else "zword",
                "gotos": int(m[3]),
            })  # fmt: skip
    return pd.DataFrame(rows)


def bars(data, x, y, path, title, ylabel, log=False, order=None) -> None:
    plt.figure(figsize=(12, 6))
    ax = sns.barplot(
        data=data, x=x, y=y, hue="tool", order=order,
        palette=TOOL_COLOR, hue_order=["Ghidra", "zword"],
        edgecolor="white", linewidth=0.5,
    )  # fmt: skip
    if log:
        ax.set_yscale("log")
    ax.set_title(title, weight="bold", pad=14)
    ax.set_xlabel("")
    ax.set_ylabel(ylabel)
    ax.legend(title="")
    plt.xticks(rotation=30, ha="right")
    plt.tight_layout()
    plt.savefig(path, dpi=130)
    plt.close()


def speed_chart(times: pd.DataFrame) -> None:
    data = times[times.binary.isin(X86)]
    bars(
        data,
        "binary",
        "seconds",
        ASSETS / "speed.png",
        "Time to decompile every function (log scale, lower is better)",
        "seconds",
        log=True,
        order=X86,
    )


def memory_chart(times: pd.DataFrame) -> None:
    data = times[times.binary.isin(X86)]
    bars(
        data,
        "binary",
        "memory_mib",
        ASSETS / "memory.png",
        "Peak memory (lower is better)",
        "MiB",
        order=X86,
    )


def discovery_chart(found: pd.DataFrame) -> None:
    grid = sns.catplot(
        data=found,
        x="binary",
        y="found",
        hue="tool",
        col="arch",
        kind="bar",
        palette=TOOL_COLOR,
        hue_order=["Ghidra", "zword"],
        sharex=False,
        height=5,
        aspect=1.1,
        edgecolor="white",
        linewidth=0.5,
    )
    grid.set_titles("{col_name}")
    grid.set_axis_labels("", "functions found (%)")
    grid.set(ylim=(0, 100))
    for ax in grid.axes.flat:
        ax.tick_params(axis="x", rotation=30)
        for label in ax.get_xticklabels():
            label.set_ha("right")
    grid.figure.suptitle(
        "Function discovery in stripped binaries", weight="bold", y=1.03
    )
    grid.savefig(ASSETS / "discovery.png", dpi=130)
    plt.close()


def gotos_chart(data: pd.DataFrame) -> None:
    bars(
        data,
        "binary",
        "gotos",
        ASSETS / "gotos.png",
        "goto statements on the functions both tools found (fewer is cleaner)",
        "goto count",
        order=X86,
    )


setup()
ASSETS.mkdir(exist_ok=True)
times = timing()
speed_chart(times)
memory_chart(times)
discovery_chart(discovery())
gotos_chart(gotos())
print("wrote", *(p.name for p in sorted(ASSETS.glob("*.png"))))
