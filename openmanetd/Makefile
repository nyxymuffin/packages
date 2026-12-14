include $(TOPDIR)/rules.mk

PKG_NAME:=openmanetd

PKG_VERSION:=1.4.0
PKG_RELEASE:=16

PKG_SOURCE_PROTO:=git
# Fork-only: MIND + ESP fixes test image with the ESP fail-closed fixes (nyxymuffin/openmanetd fix/esp-fail-closed).
PKG_SOURCE_URL:=https://github.com/nyxymuffin/openmanetd
PKG_SOURCE_VERSION:=0fcf6da762fb2efa4eeb8241ca6566fad21c28ce
PKG_HASH:=skip
PKG_MIRROR_HASH:=skip

PKG_LICENSE:=GPL-3.0
PKG_LICENSE_FILES:=LICENSE
PKG_MAINTAINER:=Corey Wagehoft

PKG_BUILD_DEPENDS:=golang/host
PKG_BUILD_PARALLEL:=1
PKG_BUILD_FLAGS:=no-mips16 gc-sections lto

GO_PKG:=github.com/openmanet/openmanetd
# Ship only the daemon, not developer tools under scripts/.
GO_PKG_BUILD_PKG:=$(GO_PKG)
GO_PKG_LDFLAGS:=-s -w
GO_PKG_LDFLAGS_X:=github.com/openmanet/openmanetd/cmd.version=$(PKG_VERSION)

include $(INCLUDE_DIR)/package.mk
include ../lang/golang/golang-package.mk

# miniaudio (via gen2brain/malgo) hardcodes -msse2 in its CGO flags for any
# GOARCH that isn't arm/arm64, breaking the mipsle cross-compile used by
# halowlink2 (ramips/mt7621) and ht-hd01-v2 (ramips/mt76x8). The noasm build
# tag falls back to scalar C. Documented in openmanetd's own CLAUDE.md.
ifeq ($(GO_ARCH),mipsle)
  GO_PKG_TAGS:=noasm
endif

define Package/openmanetd
  SECTION:=utils
  CATEGORY:=Utilities
  TITLE:=OpenMANET Manager
  DEPENDS:=$(GO_ARCH_DEPENDS) +kmod-batman-adv +alfred +libc @IPV6 +libnl-tiny +librt \
		+imbe-vocoder +libevdev +alsa-lib +kmod-usb-core +kmod-usb-audio \
		+kmod-sound-core +hidapi +libpam +ntpd
endef

define Package/openmanetd/description
A management application for openmanetd written in Go.
Includes:
- comms: A multicast push-to-talk voice application written in Go using
  miniaudio, P25 IMBE (via the imbe-vocoder helper), and evdev.
endef

define Build/Configure
	# Compile Alfred Bindings
	$(MAKE) -C $(PKG_BUILD_DIR)/internal/alfred/alfred

	$(call GoPackage/Build/Configure,$(1))
	$(call Build/Configure/Default,$(1))
endef

MAKE_FLAGS += \
	LIBNL_NAME="libnl-tiny" \
	LIBNL_GENL_NAME="libnl-tiny" \

define Package/openmanetd/conffiles
/etc/openmanetd/
endef

define Package/openmanetd/install
	# Strip and upx the binary if we're building for mipsel
	# This will compress the binary on mipsel hardware
	if [ "$(GOARCH)" = "mipsle" ]; then \
		upx --lzma --best $(GO_PKG_BUILD_BIN_DIR)/$(PKG_NAME) || true; \
	fi

	$(call GoPackage/Package/Install/Bin,$(1))

	$(INSTALL_DIR) $(1)/etc/openmanetd/
	$(INSTALL_CONF) $(CURDIR)/files/sample_config.yml $(1)/etc/openmanetd/config.yml
	$(INSTALL_DIR) $(1)/etc/config/
	$(INSTALL_CONF) $(CURDIR)/files/openmanetd.config $(1)/etc/config/openmanetd
	$(INSTALL_DIR) $(1)/etc/init.d/
	$(INSTALL_BIN) $(CURDIR)/files/openmanetd.init $(1)/etc/init.d/openmanetd
	$(INSTALL_BIN) $(CURDIR)/files/openmanetd-esp-guard.init $(1)/etc/init.d/openmanetd-esp-guard
	$(INSTALL_DIR) $(1)/etc/sysctl.d/
	$(INSTALL_DATA) $(CURDIR)/files/20-openmanetd-net.conf $(1)/etc/sysctl.d/20-openmanetd-net.conf
endef

$(eval $(call GoBinPackage,openmanetd))
$(eval $(call BuildPackage,openmanetd))
