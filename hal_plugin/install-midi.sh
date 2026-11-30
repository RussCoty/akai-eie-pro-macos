#!/bin/bash
set -euo pipefail

source_bundle=${1:?Pass the path to a signed AkaiEiePro.driver bundle}
hal=/Library/Audio/Plug-Ins/HAL
driver="$hal/AkaiEiePro.driver"
backup_dir=/Library/Audio/Plug-Ins/AkaiEiePro-backups

/usr/bin/codesign --verify --deep --strict "$source_bundle"
test -x "$source_bundle/Contents/Helpers/AkaiEieMidiBridge"

stage=$(/usr/bin/mktemp -d "$hal/.akai-eie-install.XXXXXXXX")
backup=
cleanup() {
	local status=$?
	if [[ $status != 0 && -n "$backup" && -d "$backup" && ! -e "$driver" ]]; then
		/bin/mv "$backup" "$driver"
	fi
	/bin/rm -rf "$stage"
}
trap cleanup EXIT

/usr/bin/ditto "$source_bundle" "$stage/AkaiEiePro.driver"
/usr/sbin/chown -R root:wheel "$stage/AkaiEiePro.driver"
/usr/bin/codesign --verify --deep --strict "$stage/AkaiEiePro.driver"

if [[ -d "$driver" ]]; then
	/bin/mkdir -p "$backup_dir"
	previous=$(/usr/bin/mktemp -d "$backup_dir/previous.XXXXXXXX")
	backup="$previous/AkaiEiePro.driver"
	/bin/mv "$driver" "$backup"
fi
/bin/mv "$stage/AkaiEiePro.driver" "$driver"
if [[ -n "$backup" ]]; then
	printf 'Previous driver backed up at %s\n' "$backup"
fi
/usr/bin/killall -TERM coreaudiod || true
