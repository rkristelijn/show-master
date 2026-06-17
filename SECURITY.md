# Security Policy

## Reporting a Vulnerability

If you discover a security vulnerability, please report it responsibly.

**Do NOT open a public issue.**

Instead, open a private security advisory on GitHub.

## What to include

- Description of the vulnerability
- Steps to reproduce
- Impact assessment
- Suggested fix (if any)

## Scope

- The `show-master` binary
- Audio file parsing (MP3 decoding, JSON sidecars)
- Shell command execution (aubio CLI calls)

## Out of scope

- External tools (aubio, libkeyfinder) — report to their maintainers
- Vendor libraries (miniaudio, minimp3) — report upstream
