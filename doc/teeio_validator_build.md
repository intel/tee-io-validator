# TEE-IO Device Validation Utility Build

## Setup build environment

```
# For Ubuntu
sudo apt install build-essential

# For CentOS 8
sudo dnf groupinstall 'Development Tools'
sudo dnf install dnf-plugins-core
sudo dnf config-manager --set-enabled powertools
sudo dnf install glibc-devel glibc-static

# For CentOS 9
sudo dnf groupinstall 'Development Tools'
sudo dnf install dnf-plugins-core
sudo dnf config-manager --set-enabled crb
sudo dnf install glibc-devel glibc-static

```

## Build binaries

```
git clone --single-branch -b main https://github.com/intel/tee-io-validator.git
cd tee-io-validator
git submodule update --init --recursive
cd teeio-validator
mkdir build
cd build
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Debug -DCRYPTO=mbedtls ..
make -j
```
Below binaries are generated in `build/bin` directory.
- teeio_validator
- lside
- setide

### Example CMake commands

Here provides more CMake commands to replace the command in [Build binaries](#build-binaries)

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Debug -DCRYPTO=mbedtls ..
```

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Release -DCRYPTO=mbedtls ..
```

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Debug -DCRYPTO=openssl ..
```

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Release -DCRYPTO=openssl ..
```

### SPDM 1.4 PQC requester

The ML-DSA-87 and ML-KEM-1024 requester profile requires the OpenSSL backend.
Configure the build with:

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Debug -DCRYPTO=openssl ..
```

Use `spdm_version=1.4` in the `[Main]` section to pin negotiation to SPDM 1.4,
or leave the default `spdm_version=auto` to advertise all versions supported by
the bundled libspdm.

For SPDM conformance tests, set `pqc_asym_algo` (for example `ML_DSA_87`) and
`kem_alg` (for example `ML_KEM_1024`) in `[Main]` to offer one PQC signature
algorithm and one KEM in addition to the classical algorithms. The default
`none` retains the existing conformance behavior. The validator stops if the
libspdm configuration in `teeio-validator/include/spdm_lib_config.h` or the
crypto backend does not support the selected algorithm; the default
configuration enables only ML-DSA-87 and ML-KEM-1024. PQC algorithms require
`spdm_version` set to `auto` or `1.4`. The responder selects the algorithms,
so offering them does not guarantee their selection. Individual conformance
cases can force an older SPDM version, so select a case that permits SPDM 1.4
when testing PQC.

PQC signatures and keys are larger than the DataTransferSize of a typical
responder, so the requester must support chunking. When PQC algorithms are
configured, the validator adds CHUNK_CAP to the requester capabilities in the
`ChallengeAuth`, `Measurements`, `KeyExchangeRsp`, `FinishRsp`, `HeartbeatAck`,
`KeyUpdateAck` and `EndSessionAck` groups. The other groups keep the capabilities
set by the conformance tests.

### Unsupported critical X.509 extensions

Ignoring unsupported critical X.509 extensions is independent of the SPDM
version and requester algorithms. If the tested device certificate contains
such an extension, append `-DX509_IGNORE_CRITICAL=ON` to the CMake command:

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Debug -DCRYPTO=openssl -DX509_IGNORE_CRITICAL=ON ..
```

### DiceTcbInfo extension support

To support DiceTcbInfo extension, please use the following CMake command to replace the command in [Build binaries](#build-binaries)

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Debug -DCRYPTO=mbedtls -DX509_IGNORE_CRITICAL=ON ..
```

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Release -DCRYPTO=mbedtls -DX509_IGNORE_CRITICAL=ON ..
```

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Debug -DCRYPTO=openssl -DX509_IGNORE_CRITICAL=ON ..
```

```
cmake -DARCH=x64 -DTOOLCHAIN=GCC -DTARGET=Release -DCRYPTO=openssl -DX509_IGNORE_CRITICAL=ON ..
```

