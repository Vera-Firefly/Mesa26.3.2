set -euo pipefail

stage="$RUNNER_TEMP/mesa-install"
meson setup build --prefix /usr --libdir lib --buildtype release \
  --wrap-mode nofallback \
  -Dplatforms=x11 -Dgallium-drivers=zink,virgl,freedreno,softpipe \
  -Dvulkan-drivers=freedreno -Dfreedreno-kmds=msm \
  -Degl=enabled -Dgles1=enabled -Dgles2=enabled -Dopengl=true \
  -Dglx=dri -Dglvnd=disabled -Dgbm=enabled -Dllvm=disabled \
  -Dgallium-va=disabled -Dlmsensors=disabled -Dbuild-tests=false \
  '-Dvideo-codecs=[]'
meson compile -C build -j "$(nproc)"
meson install -C build --destdir "$stage" --no-rebuild --strip

test -f "$stage/usr/lib/libEGL.so.1"
test -f "$stage/usr/lib/libGL.so.1"
test -f "$stage/usr/lib/libvulkan_freedreno.so"
mkdir -p "$stage/usr/share/licenses/mesa" dist
cp docs/license.rst "$stage/usr/share/licenses/mesa/"
cp -r licenses "$stage/usr/share/licenses/mesa/"
version="$(tr -d '\r\n' < VERSION)"
tar -czf "dist/mesa-$version-linux-x64.tar.gz" -C "$stage" .
