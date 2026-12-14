# Changelog

## v0.1.1 (unreleased)

- Added distro-specific Arch, DEB and RPM builds and an AppImage build with separately installable system integration.
- Added a CI matrix, clean-container installation checks and release artifact checksums.
- Centralized the early udev rule and prefix-aware systemd unit installation in CMake.
- Kept the QML singleton beside its generated module descriptor for Qt releases without QTP0004.

## v0.1.0

- Raised the Static brightness limit to 100. The Breathing limit remains 90. The existing per-zone brightness field and INI format are retained.

- Added complete English, Russian and Simplified Chinese catalogs for the Qt Quick interface, diagnostics and CLI.
- Added a persistent language selector with system locale detection and English fallback.
- Added the Catppuccin Macchiato — Arch Edition theme with live switching and the original theme as the default.
- Added twelve named quick color presets using the existing color picker.
- Added hardware-free screenshots for all four pages and automated localization and compatibility checks.
- Added English and Russian guides while preserving the original Simplified Chinese documentation.
