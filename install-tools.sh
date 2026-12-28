#!/usr/bin/env bash
set -euo pipefail

# Install devkitPro pacman and 3DS toolchain
echo "=== Installing devkitPro pacman ==="
wget -U "dkp-apt" https://apt.devkitpro.org/install-devkitpro-pacman -O /tmp/install-devkitpro-pacman
chmod +x /tmp/install-devkitpro-pacman
sudo /tmp/install-devkitpro-pacman

sudo apt-get update -qq
sudo apt-get install -y devkitpro-pacman

# Fix /etc/mtab for pacman
sudo ln -sf /proc/self/mounts /etc/mtab

# Install 3DS dev group
sudo /opt/devkitpro/pacman/bin/pacman -S --noconfirm 3ds-dev

# Export env
echo 'export DEVKITPRO=/opt/devkitpro' >> ~/.bashrc
echo 'export DEVKITARM=$DEVKITPRO/devkitARM' >> ~/.bashrc
echo 'export PATH=$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PATH' >> ~/.bashrc

# Install makerom and bannertool for Linux x86_64 via qemu or download prebuilt
echo "=== Downloading makerom and bannertool ==="
mkdir -p /opt/devkitpro/tools/bin

ARCH=$(uname -m)
if [[ "$ARCH" == "x86_64" ]]; then
  # Native x86_64
  wget -qO /tmp/makerom.zip https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.19.0/makerom-v0.19.0-ubuntu_x86_64.zip
  unzip -q /tmp/makerom.zip -d /tmp/makerom
  wget -qO /tmp/bannertool.zip https://github.com/Epicpkmn11/bannertool/releases/download/v1.2.2/bannertool.zip
  unzip -q /tmp/bannertool.zip -d /tmp/bannertool
  cp /tmp/makerom/makerom /opt/devkitpro/tools/bin/makerom
  cp /tmp/bannertool/linux-x86_64/bannertool /opt/devkitpro/tools/bin/bannertool
elif [[ "$ARCH" == "aarch64" || "$ARCH" == "arm64" ]]; then
  # ARM64: compile makerom from source and use qemu for bannertool
  echo "ARM64 detected - compiling makerom from source"
  wget -qO /tmp/makerom.tar.gz https://github.com/3DSGuy/Project_CTR/archive/refs/tags/makerom-v0.19.0.tar.gz
  tar -xzf /tmp/makerom.tar.gz -C /tmp
  cd /tmp/Project_CTR-makerom-v0.19.0/makerom
  # Install build deps
  sudo apt-get install -y build-essential libmbedtls-dev liblzma-dev libyaml-dev
  make -j$(nproc)
  cp bin/makerom /opt/devkitpro/tools/bin/makerom

  # bannertool x86_64 via qemu
  echo "Downloading x86_64 bannertool for qemu emulation"
  wget -qO /tmp/bannertool.zip https://github.com/Epicpkmn11/bannertool/releases/download/v1.2.2/bannertool.zip
  unzip -q /tmp/bannertool.zip -d /tmp/bannertool
  cp /tmp/bannertool/linux-x86_64/bannertool /opt/devkitpro/tools/bin/bannertool-x86_64
  # Create wrapper
  cat > /opt/devkitpro/tools/bin/bannertool <<'EOS'
#!/usr/bin/env bash
exec qemu-x86_64-static /opt/devkitpro/tools/bin/bannertool-x86_64 "$@"
EOS
  chmod +x /opt/devkitpro/tools/bin/bannertool
else
  echo "Unsupported architecture: $ARCH"
  exit 1
fi
chmod +x /opt/devkitpro/tools/bin/makerom /opt/devkitpro/tools/bin/bannertool || true

echo "=== Tools installed ==="
echo "DEVKITPRO=/opt/devkitpro"
echo "DEVKITARM=/opt/devkitpro/devkitARM"
echo "Run: source /etc/profile.d/devkit-env.sh"
