#!/usr/bin/env python3
"""Gives Kode's screenshot demo project (tools/screenshots/demo/aurora in
Kode, copied by its docshot.sh) a git history for the README's images:
three authors over five months, a remote one commit behind, a feature
branch that conflicts with main, a worktree, a stash and changes of each
kind in the work tree.

Usage: demo_repo.py DEMO AURORA
  DEMO: Kode's tools/screenshots/demo/aurora; AURORA: docshot's copy of it
  (its files and history made again from DEMO each time; build/ kept)
"""

import os
import pathlib
import shutil
import subprocess
import sys

demo = pathlib.Path(sys.argv[1]).resolve()
root = pathlib.Path(sys.argv[2]).resolve()
remote = root.parent / "remotes" / "aurora.git"
worktrees = root.parent / "aurora-worktrees"

AUTHORS = {
    "ingrid": ("Ingrid Berg", "ingrid@aurora.example"),
    "tomas": ("Tomás Rivera", "tomas@aurora.example"),
    "mei": ("Mei Tanaka", "mei@aurora.example"),
}


def git(*args, cwd=root):
    subprocess.run(["git", *args], cwd=cwd, check=True, stdout=subprocess.DEVNULL)


def commit(who, date, message, *paths):
    name, email = AUTHORS[who]
    env = dict(os.environ, GIT_AUTHOR_NAME=name, GIT_AUTHOR_EMAIL=email,
               GIT_COMMITTER_NAME=name, GIT_COMMITTER_EMAIL=email,
               GIT_AUTHOR_DATE=date + "T10:24:00", GIT_COMMITTER_DATE=date + "T10:24:00")
    subprocess.run(["git", "add", "--", *(paths or ["."])], cwd=root, check=True)
    subprocess.run(["git", "commit", "-qm", message], cwd=root, check=True, env=env)


def read(path):
    return (root / path).read_text()


def write(path, text):
    (root / path).parent.mkdir(parents=True, exist_ok=True)
    (root / path).write_text(text)


def edit(path, old, new):
    text = read(path)
    assert old in text, (path, old)
    write(path, text.replace(old, new, 1))


# The files as they end up; the history leads to them.
final = {p.relative_to(demo).as_posix(): p.read_text()
         for p in demo.rglob("*") if p.is_file() and "build" not in p.parts}
for path in root.iterdir():
    if path.name != "build":
        shutil.rmtree(path) if path.is_dir() else path.unlink()
for path, text in final.items():
    write(path, text)
shutil.rmtree(remote, ignore_errors=True)
shutil.rmtree(worktrees, ignore_errors=True)
git("init", "-q", "-b", "main")
git("config", "user.name", "Ana Lima")
git("config", "user.email", "ana@aurora.example")

forecast = final["src/Forecast.cpp"]
recompute_start = forecast.index("void Forecast::recompute()")
hours_start = forecast.index("QVariantList Forecast::hours()")
early = (forecast[:hours_start]
         + "void Forecast::recompute()\n{\n    m_trend = pressureSlope(m_readings);\n    emit updated();\n}\n\n"
         + "} // namespace aurora\n")
early = early.replace("constexpr qsizetype window{12}; // readings in the trend",
                      "constexpr qsizetype window{24};")
early = early.replace("// Least-squares slope of the pressure, in hPa per reading.",
                      "// The pressure's slope.")
for path in list((root / "tools").glob("*")) + [root / "qml/HourCard.qml"]:
    path.unlink()
write("src/Forecast.cpp", early)
write("README.md", "# Aurora\n\nA small weather station.\n")
commit("ingrid", "2026-07-14", "Aurora: readings and the station's model")

write("src/Forecast.cpp", forecast[:recompute_start].replace(
    "constexpr qsizetype window{12}; // readings in the trend", "constexpr qsizetype window{24};").replace(
    "// Least-squares slope of the pressure, in hPa per reading.", "// The pressure's slope.")
    + forecast[recompute_start:])
commit("tomas", "2026-08-02", "Forecast: the next six hours from the pressure trend")

write("qml/HourCard.qml", final["qml/HourCard.qml"])
commit("mei", "2026-09-10", "QML: a card for each hour of the forecast")

write("tools/fetch_readings.py", final["tools/fetch_readings.py"])
commit("ingrid", "2026-10-05", "Tools: fetch a day of a station's readings")

write("src/Forecast.cpp", forecast)
commit("tomas", "2026-10-21", "Forecast: a shorter trend window, twelve readings")

write("README.md", final["README.md"])
commit("mei", "2026-11-18", "README: building and running")
git("tag", "v0.9.0")

# The remote has everything until here.
git("init", "-q", "--bare", str(remote), cwd=root.parent)
git("remote", "add", "origin", str(remote))
git("push", "-q", "-u", "origin", "main")

# A feature branch that changes the wind as main does: they conflict.
git("switch", "-q", "-c", "feature/wind-gusts")
edit("src/Forecast.cpp",
     "        next.windSpeed = std::max(0.0, last.windSpeed - m_trend * 1.5 * hour);\n",
     "        // Gusts grow with the pressure's fall.\n"
     "        next.windSpeed = std::max(0.0, last.windSpeed - m_trend * 2.2 * hour);\n"
     "        next.gust = next.windSpeed * 1.4;\n")
commit("mei", "2026-11-24", "Forecast: gusts from the pressure's fall")
git("push", "-q", "-u", "origin", "feature/wind-gusts")
git("switch", "-q", "main")
edit("src/Forecast.cpp",
     "        next.windSpeed = std::max(0.0, last.windSpeed - m_trend * 1.5 * hour);\n",
     "        next.windSpeed = std::clamp(last.windSpeed - m_trend * 1.5 * hour, 0.0, 40.0);\n")
commit("tomas", "2026-11-26", "Forecast: wind never above 40 m/s")

# A worktree on its own branch, based on main.
git("worktree", "add", "-q", "-b", "feature/hourly-chart", str(worktrees / "hourly-chart"))
git("config", "branch.feature/hourly-chart.kodeBase", "main")
git("branch", "-q", "release/0.9", "v0.9.0")

# A stash.
edit("qml/HourCard.qml", "\n", "\n// A darker card at night.\n")
git("stash", "push", "-q", "-m", "Darker cards at night")

# The work tree: staged, changed and new files.
edit("README.md", "## Layout", "## Running\n\n`--station` names one of `data/stations.json`.\n\n## Layout")
git("add", "README.md")
edit("src/Forecast.cpp", "constexpr qsizetype hoursAhead{6};", "constexpr qsizetype hoursAhead{12};")
edit("src/Forecast.cpp", "        // Falling pressure: cooler and windier.\n",
     "        // Falling pressure: cooler and windier, by the hour.\n")
edit("qml/ForecastView.qml", "            spacing: 12\n", "            spacing: 8\n            clip: true\n")
write("data/bergen.json", '{ "station": "bergen", "readings": [] }\n')
print(root)
