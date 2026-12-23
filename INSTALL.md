# Install ANALOGBEAST FIELD v1.4.0

Requires an OP-1 Field running **OS 1.7.3** with **open-field Base 65+**. The tested build used Base 88. Earlier than Base 65, the loader skips this pack because it needs native `more` support. Card level 10 is a separate API level.

1. Back up your sounds, slots and previous pack. If you have stock firmware, follow the [official open-field guide](https://github.com/LaP0573/open-field/blob/main/docs/guide.md) first.
2. Download [analogbeast.pack](https://github.com/dzwerg/analogBEAST-field/releases/download/v1.4.0/analogbeast.pack) from the [stable release](https://github.com/dzwerg/analogBEAST-field/releases/tag/v1.4.0). The native Blackfin pack is **32,524 bytes**, version **140**.
3. Verify SHA-256 using one command below. If the digest differs, stop and download a fresh copy.
4. Boot normally, connect via USB and open the [open-field installer](https://lap0573.github.io/open-field/). Click **connect**, then **+** in Packs to select the verified file. If the catalog already offers **analogbeast v140**, you can select that entry instead. Keep only one copy of the pack.
5. Review the changes, send them and confirm with **T1** on the OP-1 Field. **T2** cancels. Follow any restart prompt.
6. Select the `analogbeast` synth and try `analogbeast_init` at low volume. Press orange to change pages. To verify recall, edit a sound, wait for sync to finish, save under a new name and reload it.

## Verify the download

Expected SHA-256 for `analogbeast.pack`

```text
c93ad174a0ae01a8659f4c30e7c8f06a15f05c5291a4d3bcc7a15912377650ae
```

In PowerShell, from the download directory

```powershell
Get-FileHash .\analogbeast.pack -Algorithm SHA256
```

On macOS or Linux

```sh
shasum -a 256 analogbeast.pack
```

## Troubleshooting

If a pack is left out, check OS, Base, available memory and duplicate files. Hold HELP during startup to bypass packs if needed. See [adding a feature](https://github.com/LaP0573/open-field/blob/main/docs/guide.md#adding-a-feature) for the official disk-mode alternative and [the playing guide](README.md#save-and-recall-presets) for preset warnings.
