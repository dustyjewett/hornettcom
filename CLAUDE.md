# CLAUDE.md

This file provides guidance to Claude Code when working with code in this repository.

## Repository Overview

This is the Hornettcom project - an open source intercom network system with BYOD support, mobile battery operation, full-duplex communication, and local short-range networking.

## Project Plan Management

ALWAYS maintain PROJECT_PLAN.md as the central planning document:
- Update task status by changing `[ ]` to `[x]` when tasks are completed
- Add new tasks to appropriate phases as they are identified
- Update the "Current Status" section to reflect current progress
- When starting work on a new phase, update the status section accordingly
- Track both planning decisions and implementation progress in the plan

## Development Guidelines

- Follow the phased approach outlined in PROJECT_PLAN.md
- Prioritize FCC compliance research before hardware implementation
- Focus on power efficiency throughout all design decisions
- Maintain compatibility with standard TRRS headphone connections
- Document all technical decisions and trade-offs in PROJECT_PLAN.md

## ESP-IDF Environment

ESP-IDF is installed at `~/projects/personal/esp-idf/`
To set up the environment, use: `source ~/projects/personal/esp-idf/export.sh`

## Git Commit Guidelines

ALWAYS commit code changes frequently and consistently:

**When to commit:**
- After completing any significant code change or fix (even small ones)
- When completing a logical unit of work (e.g., fixing build errors, updating documentation, adding features)
- At natural stopping points in development
- Before and after major refactoring or cleanup work
- When reaching milestones in development phases

**Commit message format:**
ALWAYS write commit messages that explain WHY changes were made, not WHAT was changed:
- Focus on the motivation, purpose, or problem being solved
- Avoid describing the obvious mechanics of the change
- Example: "Establish project structure to enable systematic development" instead of "Add PROJECT_PLAN.md and update CLAUDE.md"
- Keep the first line under 50 characters when possible
- Use imperative mood ("Fix bug" not "Fixed bug" or "Fixes bug")

**Important:** DO NOT wait for explicit user requests to commit. Proactively commit all work as you complete it.

# important-instruction-reminders
Do what has been asked; nothing more, nothing less.
NEVER create files unless they're absolutely necessary for achieving your goal.
ALWAYS prefer editing an existing file to creating a new one.
NEVER proactively create documentation files (*.md) or README files. Only create documentation files if explicitly requested by the User.
