#!/bin/bash
# Fetches Valve's Steam Runtime 3 SDK (1.2 GB, 3.7 GB unpacked), which SteamRuntime.cmake builds against, into the folder given:
#
#   steam-runtime.sh ~/steamrt3-sdk
set -e
version=3.0.20261110.268881
sum=89e18e0b0605609b1313e3177ae90a4cac04bb765a13ddc1692c8da5c2898ef1
name=com.valvesoftware.SteamRuntime.Sdk-amd64%2Ci386-sniper-sysroot.tar.gz
folder=${1:?usage: steam-runtime.sh <folder>}
mkdir -p "$folder"
cd "$folder"
curl --fail --location --output sysroot.tar.gz "https://repo.steampowered.com/steamrt3/images/$version/$name"
echo "$sum  sysroot.tar.gz" | sha256sum --check
tar --extract --gzip --file sysroot.tar.gz --exclude='./dev/*' --exclude=./usr/share/doc --exclude=./usr/share/locale --exclude=./usr/lib/i386-linux-gnu
rm sysroot.tar.gz

# Links to whole paths would lead into the system it is unpacked on.
find . -type l -lname '/*' | while read -r link; do
	target=$PWD$(readlink "$link")
	if [ -e "$target" ]; then
		ln --symbolic --force --no-dereference "$(realpath --no-symlinks --relative-to="$(dirname "$link")" "$target")" "$link"
	fi
done

# The one tool of the SDK's a build runs, with the libraries it was made for: this system's own writes code for a newer Wayland.
cat > wayland-scanner <<END
#!/bin/sh
exec "$PWD/lib64/ld-linux-x86-64.so.2" --library-path "$PWD/lib/x86_64-linux-gnu:$PWD/usr/lib/x86_64-linux-gnu" "$PWD/usr/bin/wayland-scanner" "\$@"
END
chmod +x wayland-scanner
echo "Set STEAM_RUNTIME_SDK to $PWD"
