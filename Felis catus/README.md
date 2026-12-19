# Felis catus for Genoma

Choose **Open** in Genoma, select a .genoma file and press Space. Each project uses the built-in instruments. The score shows five tracks at a time. Click the bank control above track 1 to switch to tracks 6–10. For individual records use **Import** with the matching .fasta file. The WAV files contain the first 24 seconds with a short fade.

## Cat Nocturne

Ten complete mitochondrial genome records from [NCBI Nucleotide](https://www.ncbi.nlm.nih.gov/nuccore/NC_001700.1) play at 76 BPM in D minor pentatonic. The original headers and sequences are in `Originals/NCBI-mitochondria.fasta`. The shorter track labels distinguish the cats in the mixer. The project retains every base. Genoma skips any final group shorter than nine letters during playback.

| Track | Label | NCBI accession | Bases |
|---|---|---|---:|
| 1 | Reference | [NC_001700.1](https://www.ncbi.nlm.nih.gov/nuccore/NC_001700.1) | 17,009 |
| 2 | Cat 75 | [OR077826.1](https://www.ncbi.nlm.nih.gov/nuccore/OR077826.1) | 16,437 |
| 3 | Cat 105 | [OR077767.1](https://www.ncbi.nlm.nih.gov/nuccore/OR077767.1) | 16,438 |
| 4 | Cat 17 | [OR077780.1](https://www.ncbi.nlm.nih.gov/nuccore/OR077780.1) | 16,437 |
| 5 | Cat 2 | [OR077790.1](https://www.ncbi.nlm.nih.gov/nuccore/OR077790.1) | 16,437 |
| 6 | Cat 30 | [OR077791.1](https://www.ncbi.nlm.nih.gov/nuccore/OR077791.1) | 16,437 |
| 7 | Cat 31 | [OR077792.1](https://www.ncbi.nlm.nih.gov/nuccore/OR077792.1) | 16,437 |
| 8 | Cat 32 | [OR077793.1](https://www.ncbi.nlm.nih.gov/nuccore/OR077793.1) | 16,437 |
| 9 | Cat 35 | [OR077794.1](https://www.ncbi.nlm.nih.gov/nuccore/OR077794.1) | 16,437 |
| 10 | Cat 36 | [OR077795.1](https://www.ncbi.nlm.nih.gov/nuccore/OR077795.1) | 16,437 |

## Cat Chromosomes

Ten excerpts from two whole-genome assemblies play at 92 BPM in F Dorian. The first five tracks use [UCSC felCat9](https://hgdownload.soe.ucsc.edu/goldenPath/felCat9/bigZips/). The other five use [NCBI Fca126](https://www.ncbi.nlm.nih.gov/datasets/genome/GCF_018350175.1/). Each excerpt contains 18,432 letters or 2,048 musical events. Coordinates are one-based and inclusive. The selections use the first continuous span of A, C, G and T of that length on each chromosome, converted to uppercase.

| Track | Assembly and chromosome | Source record | Range |
|---|---|---|---|
| 1 | felCat9 A1 | chrA1 | 1-18432 |
| 2 | felCat9 B1 | chrB1 | 1-18432 |
| 3 | felCat9 C1 | chrC1 | 1-18432 |
| 4 | felCat9 D1 | chrD1 | 1-18432 |
| 5 | felCat9 E1 | chrE1 | 1-18432 |
| 6 | Fca126 A1 | NC_058368.1 | 1-18432 |
| 7 | Fca126 B1 | NC_058371.1 | 1-18432 |
| 8 | Fca126 C1 | NC_058375.1 | 1-18432 |
| 9 | Fca126 D1 | NC_058377.1 | 1-18432 |
| 10 | Fca126 E1 | NC_058381.1 | 1-18432 |

## Whole-genome archives

The two original compressed FASTA files in `Originals` exceed Genoma’s 16 MB text import limit. Both match the publishers’ MD5 checksums. Keep them compressed for storage and use the smaller files above for playback.

- `felCat9.fa.gz` · 812,014,328 bytes · `0953d52e7057a21163cb5dce134d3bf1`
- `GCF_018350175.1_F.catus_Fca126_mat1.0_genomic.fna.gz` · 768,361,105 bytes · `d271b9b06c5270d2d662534df8a4fcd9`
