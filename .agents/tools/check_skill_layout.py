#!/usr/bin/env python3
"""Check the skill directory layout that makes the skills visible to every tool.

`.claude/skills/` holds the skills. Codex and Gemini CLI read only
`.agents/skills/`, so each skill needs a symlink there. Also checks that
every agent registry entry points at its `.claude/agents/<short_name>.md`.
Standard library only.
"""

import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SKILLS = ROOT / ".claude" / "skills"
LINKS = ROOT / ".agents" / "skills"
LEGACY = ROOT / ".github" / "skills"
REGISTRY = ROOT / ".github" / "agents" / "_shared" / "agent-registry.yml"


def main():
    problems = []
    names = sorted(p.name for p in SKILLS.iterdir())
    for name in names:
        skill_file = SKILLS / name / "SKILL.md"
        if (SKILLS / name).is_symlink() or not skill_file.is_file():
            problems.append(
                f".claude/skills/{name}: must be a directory with a SKILL.md"
            )
            continue
        text = skill_file.read_text(encoding="utf-8")
        front = text.split("\n---", 1)[0] if text.startswith("---\n") else ""
        declared = re.search(r"^name: (\S+)$", front, re.M)
        if not declared or declared.group(1) != name:
            problems.append(f"{name}: frontmatter `name` must equal the directory name")
        link = LINKS / name
        target = f"../../.claude/skills/{name}"
        if not link.is_symlink() or os.readlink(link) != target:
            problems.append(f".agents/skills/{name}: must be a symlink to {target}")
    present = LINKS.iterdir() if LINKS.is_dir() else []
    extra = sorted(p.name for p in present if p.name not in names)
    problems.extend(f".agents/skills/{name}: no such skill" for name in extra)
    if LEGACY.exists() or LEGACY.is_symlink():
        problems.append(".github/skills: must not exist; skills live in .claude/skills")
    registry = REGISTRY.read_text(encoding="utf-8")
    entries = re.findall(
        r"^\s+short_name: (\S+)\n(?:.*\n)*?\s+path: (\S+)$", registry, re.M
    )
    if len(entries) != len(re.findall(r"^\s+short_name: ", registry, re.M)):
        problems.append("agent-registry.yml: every entry needs a `path`")
    for short_name, path in entries:
        expected = f".claude/agents/{short_name}.md"
        if path != expected or not (ROOT / path).is_file():
            problems.append(
                f"agent-registry.yml: {short_name}: path must be {expected}"
            )
    for problem in problems:
        print(problem, file=sys.stderr)
    if not problems:
        print(f"{len(names)} skills are laid out correctly.")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
