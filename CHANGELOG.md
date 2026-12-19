# Changelog

This file lists what changed in each release of SimOptix, newest first. Each version links to its
release on GitHub.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the version numbers
follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html). While the version starts with 0, a
new minor version, such as 0.2.0, may also change how you set SimOptix up or what it needs.

## [0.3.0] - 2026-12-19

### Changed

- OpenXR Mirror and the Performance Overlay now work in OpenXR games that use Direct3D 11 (DX11), not only in Le Mans Ultimate.
- The Performance Overlay shows `--` when a reading isn't available, for example when no game runs. Before, it showed no number.
- If a program uses the OpenXR layer when you install, update or uninstall the layer, SimOptix Setup asks you to close the VR games and apps that use OpenXR. Before, it mentioned only Le Mans Ultimate.
- With no game running, the properties of Pimax Mirror and OpenXR Mirror show "Start a game in VR". Before, they showed "Start LMU in VR".

## [0.2.0] - 2026-12-13

### Added

- OpenXR Mirror has a Headset Eye setting: Left or Right. It needs the OpenXR layer from the same release.
- The Debug setting has a hint.

### Changed

- **Record a lap** records the lap at the dimensions of the left eye image of the game, not at a maximum of 2560 pixels wide. With OpenXR Mirror, the demo thus shows the full resolution of the game.

## [0.1.1] - 2026-11-29

### Added

- VR Mirror, an OBS plugin with two sources that show the stabilized headset view: Pimax Mirror and OpenXR Mirror.
- Overlays, an OBS plugin with two sources: G-Meter Overlay and Performance Overlay.
- The signed SimOptix OpenXR layer, which the OpenXR Mirror and Performance Overlay sources need.
- SimOptix Setup, which installs or removes both plugins and the OpenXR layer.

[0.3.0]: https://github.com/antonpodolsky/simoptix/releases/tag/v0.3.0
[0.2.0]: https://github.com/antonpodolsky/simoptix/releases/tag/v0.2.0
[0.1.1]: https://github.com/antonpodolsky/simoptix/releases/tag/v0.1.1
