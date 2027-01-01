"""The search in files, when there is no index to ask or one that is out of date."""

import os
import subprocess
from pathlib import Path

PROGRAM = Path(__file__).parents[1] / "src/session/bin/darwinism-search-contents"


def program(folder, name, text):
    path = folder / name
    path.write_text("#!/bin/sh\n" + text)
    path.chmod(0o755)


def search(tmp_path, status, *arguments):
    programs = tmp_path / "programs"
    programs.mkdir()
    program(programs, "balooctl6", f"echo '{status}'\necho 'Total files indexed: 31977'\n")
    program(programs, "baloosearch6", "echo /from/the/index.txt\n")
    environment = {**os.environ, "PATH": f"{programs}:{os.environ['PATH']}"}
    result = subprocess.run(["sh", PROGRAM, *arguments], env=environment, capture_output=True, text=True, check=True)
    return sorted(result.stdout.split("\n")[:-1])


def test_a_running_index_answers(tmp_path):
    assert search(tmp_path, "Baloo File Indexer is running", "needle", tmp_path) == ["/from/the/index.txt"]


def test_files_are_read_while_the_index_stands_still(tmp_path):
    place = tmp_path / "home"
    deep = place / "a/b/c/d/e"
    deep.mkdir(parents=True)
    (deep / "deep.txt").write_text("a Needle here")
    (place / "two words.md").write_text("needle")
    (place / ".hidden.txt").write_text("needle")
    (place / "other.txt").write_text("nothing")
    found = search(tmp_path, "Baloo File Indexer is not running", "needle", place)
    assert found == sorted([str(deep / "deep.txt"), str(place / "two words.md")])
