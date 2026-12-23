# Publishing to the open-field catalog

ANALOGBEAST FIELD v1.4.0 uses the existing [analogbeast entry](https://github.com/LaP0573/open-field/blob/main/catalog/packs/analogbeast.json) under `synths`. It pins a reviewed commit. A GitHub release alone does not update the installer.

1. Keep the hardware-tested `analogbeast.pack` in the public repository. Check the version, size and digest against [the release notes](RELEASE-NOTES.md). The installer fetches the repository file at the pinned commit and verifies it.
2. Maintain [changes.json](changes.json) on the default branch. The installer reads this file for its **What's new** panel and shows notes up to the listed pack version.
3. Update only `catalog/packs/analogbeast.json` in an open-field fork. Set the full commit SHA, pack version, byte count and SHA-256. Keep the picture hash and size in sync. The card requires level 10 and the native `more` capability provided by Base 65+.
4. Run `python -I tools/catalog_check.py --files <folder>` from open-field with the listed packs by this author in that folder. Open a pull request with source, hardware results and download links. The listing workflow checks the files. After review and merge, the next Pages deployment publishes the update.

See [open-field catalog rules](https://github.com/LaP0573/open-field/blob/main/docs/catalog.md).
