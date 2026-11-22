# syntax=docker/dockerfile:1
# Toolchain of gnd (README.md, section "Devcontainer"): Ubuntu 26.04 LTS with
# - STM32CubeCLT for the firmware (arm-none-eabi-gcc, CMake, Ninja, ST-LINK_gdbserver, STM32CubeProgrammer),
# - Clang for everything that runs on the PC (tests, simulations, pc_basic), plus clangd, clang-tidy, clang-format,
# - Python with the packages of the tools (msgflow: libclang). The msgflow viewer runs on Windows
#   (tools/msgflow_viewer/README.md), not in the container.
#
# The STM32CubeCLT can only be downloaded with an ST account: its installer must be in .devcontainer/downloads/ (not
# checked in). It is only mounted while building, so it does not end up as a layer of the image. The image contains
# the STM32CubeCLT and is therefore built locally, not published (ST license SLA0048).
#
# Build context: the repository root (devcontainer.json); .dockerignore lets only the files used here through.

FROM ubuntu:26.04

# STM32CubeCLT 1.23.0 (GCC 14.3.1, CMake 4.4.3), as cmake/arm-none-eabi-cortex-m33.cmake expects.
ARG CLT_VERSION=1.23.0
ARG CLT_ZIP=stm32cubeclt_1.23.0-Lin-Deb-x86_64.sh.zip
ARG CLT_SHA256=29b91ad48ff4bb09cd16479654690b0b01be6fd5933203d6fca2527ee8c97306
# Clang of the Ubuntu archive, as cmake/host-toolchain.cmake expects.
ARG LLVM_VERSION=22
# Python interface to libclang for tools/msgflow/msgflow.py (brings libclang itself, independent of LLVM_VERSION).
ARG PY_LIBCLANG_VERSION=18.1.1
ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
	&& apt-get install -y --no-install-recommends \
		ca-certificates git less nano sudo unzip \
		picocom \
		python3 python3-pip python-is-python3 \
		clang-${LLVM_VERSION} lld-${LLVM_VERSION} llvm-${LLVM_VERSION} libclang-rt-${LLVM_VERSION}-dev \
		clangd-${LLVM_VERSION} clang-tidy-${LLVM_VERSION} clang-format-${LLVM_VERSION} \
		gdb \
		libusb-1.0-0 udev \
	&& rm -rf /var/lib/apt/lists/* \
	&& for tool in clangd clang-tidy clang-format llvm-cov llvm-profdata; do \
		ln -s /usr/bin/${tool}-${LLVM_VERSION} /usr/local/bin/${tool}; \
	done

# STM32CubeCLT: the installer (makeself archive) is only unpacked; its three .deb packages are installed with apt.
# LICENSE_ALREADY_ACCEPTED skips the license prompt of the packages: the license was accepted for the download.
RUN --mount=type=bind,source=.devcontainer/downloads,target=/tmp/downloads \
	if [ ! -f /tmp/downloads/${CLT_ZIP} ]; then \
		echo "error: .devcontainer/downloads/${CLT_ZIP} is missing (download STM32CubeCLT-DEB ${CLT_VERSION} from st.com)"; \
		exit 1; \
	fi \
	&& echo "${CLT_SHA256}  /tmp/downloads/${CLT_ZIP}" | sha256sum --check --strict \
	&& mkdir /tmp/clt && cd /tmp/clt \
	&& unzip -q /tmp/downloads/${CLT_ZIP} \
	&& sh ./stm32cubeclt_*.sh --noexec --noprogress --nox11 --target /tmp/clt/packages \
	&& apt-get update \
	&& LICENSE_ALREADY_ACCEPTED=1 apt-get install -y --no-install-recommends /tmp/clt/packages/*.deb \
	&& rm -rf /tmp/clt /var/lib/apt/lists/*

# The packages only set the PATH for login shells (/etc/profile.d); the toolchain files need STM32CLT_PATH, the
# projects CMake and Ninja of the STM32CubeCLT in the PATH. The compilers are not in the PATH on purpose.
ENV STM32CLT_PATH=/opt/st/stm32cubeclt_${CLT_VERSION}
ENV PATH=${STM32CLT_PATH}/CMake/bin:${STM32CLT_PATH}/Ninja/bin:${PATH}

# Python packages of the tools, into the system Python of the image (no venv: nothing else uses this Python).
RUN python -m pip install --no-cache-dir --break-system-packages --root-user-action=ignore \
	libclang==${PY_LIBCLANG_VERSION}

# User of the container: "ubuntu" of the base image (UID 1000, the same as the first user of the WSL instance, so the
# files of the working copy keep their owner), with sudo without password for experiments in the container.
RUN echo "ubuntu ALL=(ALL) NOPASSWD:ALL" > /etc/sudoers.d/ubuntu && chmod 0440 /etc/sudoers.d/ubuntu
USER ubuntu
