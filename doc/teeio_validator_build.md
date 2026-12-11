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

With `-DCRYPTO=openssl`, libspdm builds OpenSSL with its own `Configure` script and
`make`. This needs Perl 5 with the `IPC::Cmd` module (`perl-IPC-Cmd` on CentOS).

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
`none` adds no PQC algorithm. The validator stops if the
libspdm configuration in `teeio-validator/include/spdm_lib_config.h` or the
crypto backend does not support the selected algorithm; the default
configuration enables only ML-DSA-87 and ML-KEM-1024. PQC algorithms require
`spdm_version` set to `auto` or `1.4`. The responder selects the algorithms,
so offering them does not guarantee their selection. Individual conformance
cases can force an older SPDM version, so select a case that permits SPDM 1.4
when testing PQC.

With SPDM-Responder-Validator 4.0.0, `pqc_asym_algo` and `kem_alg` have no
effect in the SPDM conformance tests. The Version, Capabilities and Algorithms
test groups do not use the libspdm algorithm negotiation (the Algorithms group
builds NEGOTIATE_ALGORITHMS itself). The setup of the other test groups replaces
the requester algorithms: it offers all PQC signature algorithms and ML-KEM-512,
ML-KEM-768 and ML-KEM-1024 in addition to the classical algorithms, also when
the INI file sets `none`. So SPDM 1.4 cannot be tested with only the classical
algorithms, and if the responder selects a PQC algorithm that the build does not
enable, the test case fails.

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

