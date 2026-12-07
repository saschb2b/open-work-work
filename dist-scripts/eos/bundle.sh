#!/usr/bin/env bash
# Put internet play into a release tree (docs/architecture/epic-online-services.md#github-release-builds):
#   bash dist-scripts/eos/bundle.sh <tree> <built EOS runtime> <runtime folder in the tree>
# Run by dist-scripts/linux/package.sh and dist-scripts/windows/package.sh after they copied build/share.
#
# EOS=1 is the build's own make variable (release.yml sets it in the environment when the EOS inputs exist). Then the
# tree gets the SDK runtime the build linked and Epic's third-party notices under licenses/EOS/, and must hold the
# player config install-eos-config copied into share/warcraft-3/eos.cfg. Without EOS=1 the tree may hold neither the
# runtime nor eos.cfg: a developer's earlier EOS build must not leak its config or an unused runtime into a package.
set -euo pipefail

tree=${1:?usage: bundle.sh <tree> <built runtime> <runtime folder in tree>}
runtime=${2:?usage: bundle.sh <tree> <built runtime> <runtime folder in tree>}
dest=${3:?usage: bundle.sh <tree> <built runtime> <runtime folder in tree>}
config=$tree/share/warcraft-3/eos.cfg
# prepare_release.py writes the SDK and its notices side by side: data/eos/SDK, data/eos/ThirdPartyNotices.
notice=$(dirname "${EOS_SDK_ROOT:-data/eos/SDK}")/ThirdPartyNotices/ThirdPartySoftwareNotice.txt

if [[ ${EOS:-0} != 1 ]]; then
    if [[ -e $dest/$(basename "$runtime") || -e $config ]]; then
        echo "bundle.sh: $tree holds an EOS runtime or eos.cfg from an EOS build; rebuild without EOS or set EOS=1" >&2
        exit 1
    fi
    echo "bundle.sh: no internet play (EOS=0)"
    exit 0
fi
for need in "$runtime" "$config" "$notice"; do
    [[ -f $need ]] || { echo "bundle.sh: EOS=1 but $need is missing" >&2; exit 1; }
done
cp "$runtime" "$dest/"
mkdir -p "$tree/licenses/EOS"
cp "$notice" "$tree/licenses/EOS/"
echo "bundle.sh: internet play: $(basename "$runtime"), eos.cfg, licenses/EOS"
