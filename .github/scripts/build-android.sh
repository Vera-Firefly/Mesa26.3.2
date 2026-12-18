set -euo pipefail

cross="$RUNNER_TEMP/android.ini"
drm_build="$RUNNER_TEMP/libdrm-build"
drm_install="$RUNNER_TEMP/libdrm-install"
stage="$RUNNER_TEMP/mesa-install"
python .github/scripts/android-cross.py "$cross"

meson subprojects download libdrm
meson setup "$drm_build" subprojects/libdrm-2.4.133 \
  --cross-file "$cross" --prefix / --libdir lib \
  --buildtype release --default-library static --auto-features disabled \
  -Dtests=false -Dudev=false
meson compile -C "$drm_build" -j "$(nproc)"
meson install -C "$drm_build" --destdir "$drm_install" --no-rebuild

export PKG_CONFIG_LIBDIR="$drm_install/lib/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="$drm_install"
vulkan_drivers='[]'
if [[ "$BUILD_TURNIP" == true ]]; then
  [[ "$ANDROID_ABI" == arm64-v8a ]]
  vulkan_drivers=freedreno
fi

meson setup build --cross-file "$cross" \
  --prefix / --libdir lib --buildtype release --wrap-mode nofallback \
  -Dplatforms=android -Dplatform-sdk-version=29 \
  -Dandroid-stub=true -Dandroid-libbacktrace=disabled -Dandroid-strict=false \
  -Dgallium-drivers=zink,virgl,freedreno,softpipe \
  -Dvulkan-drivers="$vulkan_drivers" -Dfreedreno-kmds=kgsl \
  -Degl=enabled -Degl-lib-suffix=_mesa -Dgles1=enabled -Dgles2=enabled \
  -Dopengl=true -Dglx=disabled -Dgbm=disabled -Dllvm=disabled \
  -Dexpat=disabled -Dxmlconfig=disabled -Dzstd=disabled \
  -Dlmsensors=disabled -Dbuild-tests=false '-Dvideo-codecs=[]'
meson compile -C build -j "$(nproc)"
meson install -C build --destdir "$stage" --no-rebuild --strip

test -f "$stage/lib/libEGL_mesa.so"
test -f "$stage/lib/libgallium_dri.so"
if [[ "$BUILD_TURNIP" == true ]]; then
  test -f "$stage/lib/libvulkan_freedreno.so"
else
  test ! -f "$stage/lib/libvulkan_freedreno.so"
fi
mkdir -p "$stage/share/licenses/mesa" dist
cp docs/license.rst "$stage/share/licenses/mesa/"
cp -r licenses "$stage/share/licenses/mesa/"
python - "$stage/share/licenses/mesa/libdrm-license.txt" <<'PY'
import sys
from pathlib import Path

source = Path('subprojects/libdrm-2.4.133/xf86drm.c').read_text()
Path(sys.argv[1]).write_text(source[:source.index('#include')], encoding='utf-8')
PY
version="$(tr -d '\r\n' < VERSION)"
tar -czf "dist/mesa-$version-android-$ANDROID_ABI.tar.gz" -C "$stage" .
