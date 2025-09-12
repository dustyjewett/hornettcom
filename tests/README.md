# Tests

Automated testing suite for Hornettcom firmware and hardware validation.

## Test Categories

- `unit/` - Unit tests for individual modules
- `integration/` - Integration tests for component interaction
- `audio/` - Audio quality and latency tests
- `network/` - Mesh networking and protocol tests
- `power/` - Battery life and power consumption tests
- `compliance/` - FCC regulatory compliance tests

## Test Framework

Uses ESP-IDF testing framework with custom audio and network testing utilities.

## Continuous Integration

Automated testing will be integrated with version control to ensure code quality and regulatory compliance throughout development.