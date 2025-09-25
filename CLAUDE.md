# CLAUDE.md

This file provides guidance to Claude Code when working with code in this repository.

## Repository Overview

This is the Hornettcom project - an open source intercom network system with BYOD support, mobile battery operation, full-duplex communication, and local short-range networking.

## Project Plan Management

ALWAYS maintain PROJECT_PLAN.md as the central planning document:
- Update task status by changing `[ ]` to `[-]` when tasks are in progress
- Update task status by changing `[ ]` to `[x]` when tasks are completed
- Tasks are not complete until they've been validated through testing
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
- When building a new feature, ensure that you write test/validation code with esp32-debugger alongside the feature. 
  - Loosely follow a TDD approach: write test/validation first, then write code to pass the tests. 
  - Raw logs should only be used to track down issues. Validation of expected behavior must be written into esp32-debugger.
  - Feel free to create api endpoints that are easier for claude to use, alongside the esp32-debugger api.
  - Create and update esp32-debugger documentation so that you (claude) are able to utilize it properly.

## Problem-Solving Approach

**CRITICAL: When encountering technical errors or issues:**

1. **Research BEFORE Fixing**: Always search external resources (WebSearch, WebFetch) for the specific error message, API, or technology BEFORE attempting fixes
2. **Understand Root Cause**: Don't make incremental guesses - find the actual cause through documentation, examples, or community resources
3. **Avoid Fix-Retry Cycles**: If the first 1-2 attempts don't work, STOP and research immediately
4. **Use Official Sources**: Priority order for research:
   - Official framework documentation (ESP-IDF docs, API references)
   - Official examples and sample code
   - GitHub issues in the official repository
   - Stack Overflow for common patterns

**Example of WRONG approach:**
- Error: "ESP_ERR_MESH_ARGUMENT (0x4008)"
- Response: Try different config values, guess at solutions
- Result: Multiple failed attempts, wasted time

**Example of CORRECT approach:**
- Error: "ESP_ERR_MESH_ARGUMENT (0x4008)"
- Response: Immediately search "ESP-IDF v5.5.1 ESP_ERR_MESH_ARGUMENT mesh configuration"
- Find: Official docs showing proper MESH_INIT_CONFIG_DEFAULT() pattern
- Result: Fix works on first try

**When to research external resources:**
- Any framework/library error code or message
- Version-specific compatibility issues (e.g., ESP-IDF v5.5.1 vs v5.1)
- Configuration patterns for complex systems (mesh, WiFi, etc.)
- Build failures with unclear messages
- Hardware-specific setup requirements

## Self-Validation and Skepticism

**CRITICAL: Always be skeptical of your own solutions and past work:**

1. **Verify Assumptions**: Never assume previous fixes worked correctly just because they compiled or seemed to address symptoms
2. **Test Rigorously**: Always validate that solutions actually solve the underlying problem, not just surface-level symptoms
3. **Question Past Work**: When issues resurface, immediately question whether previous "fixes" were truly correct
4. **Measure Actual Behavior**: Don't rely on code changes alone - verify the system behaves as expected through testing and monitoring
5. **Document Uncertainty**: When implementing fixes, clearly note what is uncertain and needs validation

**Red flags that indicate overconfidence:**
- Marking tasks as "completed" without thorough verification
- Assuming code changes work without testing
- Not questioning why similar issues keep occurring
- Making multiple changes without isolating which one actually works
- Claiming fixes are "integrated" when they haven't been validated in the running system

**Always verify:**
- Does the mesh network actually form between devices?
- Are messages actually being sent and received?
- Do LED colors actually match expected behavior?
- Are device roles correctly assigned and functioning?
- Has firmware actually been flashed to all devices successfully?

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
