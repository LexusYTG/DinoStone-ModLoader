#!/data/data/com.termux/files/usr/bin/bash
"$(dirname "$(readlink -f "$0")")/tools/gen_bindings.sh" || exit 1
set -e
R="$(dirname "$(readlink -f "$0")")"
P="$R/android/ArkModLoader"
W="$R/apk"
M=$W/ark/AndroidManifest.xml
N="$R/native/ModLoader"
L=$W/ark/lib/arm64-v8a
ORIG=$(ls $W/original/*.apk 2>/dev/null | head -n1)
[ -n "$ORIG" ] || { echo "ERROR: poné el APK original en $W/original/" >&2; exit 1; }
mkdir -p $W/final
F=$W/final/ark-mod.apk

# --- Presentación ---
if [ -t 1 ]; then
  B=$'\e[1m'; C=$'\e[1;36m'; G=$'\e[1;32m'; R=$'\e[1;31m'; Z=$'\e[0m'
else
  B=; C=; G=; R=; Z=
fi
STAGE="inicio"
stage() {
  STAGE="$1/4 - $2"
  printf '\n%s━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n ETAPA %s\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━%s\n' "$C" "$STAGE" "$Z"
}
step() { printf '%s▸ %s%s\n' "$B" "$1" "$Z"; }
ok() { printf '%s✔ Etapa %s lista%s\n' "$G" "$STAGE" "$Z"; }
trap 's=$?; [ $s = 0 ] || printf "\n%s✘ FALLÓ en la etapa %s (código %s)%s\n" "$R" "$STAGE" $s "$Z"' EXIT

stage 1 "Compilación de nativos"
bash $N/amkmodloader.sh
ok

stage 2 "Compilación del APK"
(cd $P && gradle assembledebug)
ok

stage 3 "Integración con ARK"
mkdir -p $W && cd $W
if [ ! -f $M ]; then
  step "Desarmando el APK original"
  apktool d -s -f "$ORIG" -o ark
fi

step "Ajustando el manifest"
if ! grep -q ark.modloader.LauncherActivity $M; then
  sed -i '/android.intent.category.LAUNCHER/d' $M
  sed -i 's|</application>|<activity android:name="ark.modloader.LauncherActivity" android:exported="true"><intent-filter><action android:name="android.intent.action.MAIN"/><category android:name="android.intent.category.LAUNCHER"/></intent-filter></activity></application>|' $M
fi
grep -q 'LauncherActivity" android:screenOrientation' $M ||
  sed -i 's|LauncherActivity"|LauncherActivity" android:screenOrientation="sensorLandscape" android:configChanges="keyboard\|keyboardHidden\|orientation\|screenSize"|' $M

step "Copiando librerías nativas"
[ -f $L/libUE4.so ] || { echo "ERROR: no está $L/libUE4.so (¿el juego no es arm64?)" >&2; exit 1; }
for so in $N/build/output/*.so; do
  name=$(basename $so)
  # no pisar el libc++_shared.so que ya esté en el APK
  if [ $name = libc++_shared.so ] && [ -f $L/$name ]; then
    echo "Se mantiene el $name que ya está en el APK"
    continue
  fi
  cp -v $so $L/
done

step "Metiendo los dex"
rm -f ark/classes6[7-9].dex ark/classes[7-9][0-9].dex
D=$P/app/build/outputs/apk/debug/app-debug.apk
n=67
for d in $(unzip -Z1 $D '*.dex'); do unzip -p $D $d > ark/classes$n.dex; n=$((n+1)); done
ok

stage 4 "Preparación e instalación del APK"
step "Empaquetando"
apktool b -f ark --aapt $(command -v aapt2) -o unsigned.apk
step "Alineando y firmando"
zipalign -f -p 4 unsigned.apk aligned.apk
if [ ! -f ~/.android/debug.keystore ]; then
  mkdir -p ~/.android
  keytool -genkeypair -keystore ~/.android/debug.keystore -storepass android -keypass android -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US" || { echo "no pude crear el keystore (falta keytool/openjdk)"; exit 1; }
fi
apksigner sign --ks ~/.android/debug.keystore --ks-pass pass:android --out "$F" aligned.apk
rm -f unsigned.apk aligned.apk "$F.idsig"
echo "APK listo: $F"
step "Instalando"
adb devices
adb install -r $F
ok

step "Limpiando restos del APK original"
rm -rf "$W/ark" "$W/unsigned.apk" "$W/aligned.apk"

