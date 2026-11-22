# Source of STM32H533.svd

A copy of the corrected SVD file of the repository `svd`. That repository is not a submodule: the copy here is the
input of `gen_ral.py` (see `ral.toml`), so this library can be generated again on its own.

| | |
|---|---|
| Repository | `svd` |
| File | `out/st/stm32h5/STM32H533.svd` |
| Commit | `ce9f03fc59d40099ab252939177dbba18acbba0a` |
| SHA-256 | `24529acdeef76111221bb06d7eaa7ecf858086848d88a960671ad801d1c35c3f` |
| Made from | `vendor/st/stm32h5/V2.0/STM32H533.svd` of ST with `patches/st/stm32h5/stm32h533.yaml` |

The file is stored byte for byte (`-text` in `.gitattributes`); every generated file names its SHA-256.

## Update

1. Copy `out/st/stm32h5/STM32H533.svd` of the repository `svd` here, unchanged.
2. Update the commit and the SHA-256 above.
3. Run `python extern/ralgen/gen_ral.py ral.toml` in this folder and review the changes of the generated files.
