NumCookie 1.0.0: source code (GNU General Public License v3.0)

This is the complete corresponding source of the NumWorks app numcookie.nwa that NumGames
publishes for NumCookie (sha256 f3787c912166e22485885a60f9f849a622b4101c6c7d75687b004ba13b246b05), taken from the commit that produced that build (fd2ee3ba49ec48e3616d68bd9bb39992d71f9f5c).

The game is licensed under the GNU GPL v3.0 (COPYING), because it includes code from NumPlay by Mason Chen
(https://github.com/Mason363/NumPlay, GPL-3.0): epsilon_app.h, epsilon_files.h.

Build (macOS or Linux):
  1. Install the Arm GNU toolchain (arm-none-eabi-gcc with newlib; the published build used 14.2) and Node.js.
  2. cd games/numcookie && npm ci && make build
  3. The app is games/numcookie/build/numcookie.nwa (other compiler versions may produce different bytes).

Files: games/numcookie/ (the game) and games/common/epsilon_app.h, games/common/epsilon_files.h, games/common/numgames_brand.h (included by it).
Left out because the build does not use them: the game's docs, tests and maintainers' notes.
