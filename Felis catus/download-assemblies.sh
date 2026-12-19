#!/bin/zsh
# Optional local archives. The projects are self-contained.
set -eu
cd "${0:A:h}/Originals"
download_archive() {
    local url="$1" manifest="$2" archive="${1:t}" expected
    expected=$(awk 'NR==1 {print $1}' "$manifest")
    if [[ -e "$archive" ]]; then
        if [[ "$(md5 -q "$archive")" != "$expected" ]]; then
            echo "Existing file failed checksum verification: $archive" >&2
            return 1
        fi
    else
        curl --fail --location --retry 3 --continue-at - --output "$archive.part" "$url"
        if [[ "$(md5 -q "$archive.part")" != "$expected" ]]; then
            echo "Downloaded file failed checksum verification: $archive.part" >&2
            return 1
        fi
        mv "$archive.part" "$archive"
    fi
    echo "Verified $archive"
}
download_archive 'https://hgdownload.soe.ucsc.edu/goldenPath/felCat9/bigZips/felCat9.fa.gz' felCat9.md5
name=GCF_018350175.1_F.catus_Fca126_mat1.0
download_archive "https://ftp.ncbi.nlm.nih.gov/genomes/all/GCF/018/350/175/$name/${name}_genomic.fna.gz" Fca126.md5
