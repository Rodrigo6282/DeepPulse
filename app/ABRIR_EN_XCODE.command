#!/bin/bash
# Prepares the iOS project and opens it in Xcode. Double-click in Finder.
cd "$(dirname "$0")" || exit 1

# Finder does not load the shell profile: add the usual Flutter/CocoaPods paths.
export PATH="$HOME/flutter/bin:$HOME/development/flutter/bin:$HOME/dev/flutter/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
[ -f "$HOME/.zshrc" ] && source "$HOME/.zshrc" 2>/dev/null

if ! command -v flutter >/dev/null; then
  echo "ERROR: Flutter no esta instalado o no esta en el PATH (ver COMO_PROBAR_EN_MAC.md, paso 1)."
  read -r -p "Pulsa Enter para cerrar"; exit 1
fi

set -e
flutter pub get
flutter precache --ios
# Generates ios/Flutter/Generated.xcconfig (FLUTTER_ROOT) and the Podfile, and runs pod install.
flutter build ios --config-only --no-codesign
open ios/DeepPulse.xcworkspace
echo "Listo: Xcode abierto."
