#!/usr/bin/env bash
set -e

APP_NAME="GarageHub.apk"

export JAVA_HOME="$HOME/logiciels/android-studio/jbr"
export PATH="$JAVA_HOME/bin:$PATH"

echo "== Java utilisé =="
java -version
javac -version

echo "== Sync Capacitor =="
npx cap sync android

echo "== Stop Gradle =="
cd android
./gradlew --stop || true

echo "== Build APK debug =="
./gradlew assembleDebug
cd ..

echo "== Copie APK =="
cp android/app/build/outputs/apk/debug/app-debug.apk "$APP_NAME"

echo
echo "APK généré ici :"
echo "$(pwd)/$APP_NAME"
