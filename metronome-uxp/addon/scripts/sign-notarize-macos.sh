#!/bin/bash
# Copyright (C) 2026 Lucas Ho
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Sign both macOS .uxpaddon slices with the Developer ID Application
# certificate (hardened runtime + secure timestamp), notarize them with Apple,
# and verify Gatekeeper accepts them. Adobe's Creative Cloud Marketplace
# rejects hybrid plugins whose macOS binaries are not signed AND notarized.
#
# Bare Mach-O bundles cannot be stapled; Gatekeeper looks the ticket up online.
#
# One-time setup (stores an app-specific password in the login keychain):
#   xcrun notarytool store-credentials metronome-notary \
#     --apple-id <apple-id> --team-id A26WYGVKQC
#
# Usage:
#   ./sign-notarize-macos.sh
#   SIGN_IDENTITY="Developer ID Application: …" NOTARY_PROFILE=… ./sign-notarize-macos.sh
set -euo pipefail

SIGN_IDENTITY="${SIGN_IDENTITY:-Developer ID Application: JOHN SIU-KWAN HO (A26WYGVKQC)}"
NOTARY_PROFILE="${NOTARY_PROFILE:-metronome-notary}"

cd "$(dirname "$0")/../../plugin"
ADDONS=(mac/arm64/metronome-addon.uxpaddon mac/x64/metronome-addon.uxpaddon)

for f in "${ADDONS[@]}"; do
  [ -f "$f" ] || { echo "error: missing $f — build it first" >&2; exit 1; }
  codesign --force --timestamp --options runtime --sign "$SIGN_IDENTITY" "$f"
  codesign --verify --strict -vv "$f"
done

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
ZIP="$WORK/metronome-addon-mac.zip"
ditto -c -k --keepParent mac "$ZIP"

echo "Submitting to Apple notary service (profile: $NOTARY_PROFILE)…"
if ! xcrun notarytool submit "$ZIP" --keychain-profile "$NOTARY_PROFILE" --wait \
    --output-format json > "$WORK/submit.json"; then
  cat "$WORK/submit.json" >&2 || true
fi
cat "$WORK/submit.json"
SUBMISSION_ID="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1])).get("id",""))' "$WORK/submit.json")"
STATUS="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1])).get("status",""))' "$WORK/submit.json")"

if [ "$STATUS" != "Accepted" ]; then
  echo "error: notarization status '$STATUS'" >&2
  [ -n "$SUBMISSION_ID" ] && xcrun notarytool log "$SUBMISSION_ID" --keychain-profile "$NOTARY_PROFILE" >&2
  exit 1
fi

for f in "${ADDONS[@]}"; do
  spctl -a -vvv -t install "$f"
done
echo "Signed and notarized: ${ADDONS[*]}"
