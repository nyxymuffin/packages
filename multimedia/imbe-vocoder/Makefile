include $(TOPDIR)/rules.mk

PKG_NAME:=imbe-vocoder
PKG_RELEASE:=1

PKG_SOURCE_PROTO:=git
PKG_SOURCE_URL:=https://github.com/DVMProject/dvmvocoder.git
PKG_SOURCE_DATE:=2026-11-21
PKG_SOURCE_VERSION:=e7ab96e
PKG_MIRROR_HASH:=skip

PKG_LICENSE:=GPL-2.0-only
PKG_MAINTAINER:=OpenMANET

include $(INCLUDE_DIR)/package.mk
include $(INCLUDE_DIR)/cmake.mk

# src/CMakeLists.txt replaces dvmvocoder's own top-level CMakeLists.txt and
# builds the vocoder sources straight into one static helper binary.
CMAKE_OPTIONS += -DDVMVOCODER_DIR=$(PKG_BUILD_DIR)

define Package/imbe-vocoder
  SECTION:=multimedia
  CATEGORY:=Multimedia
  TITLE:=P25 IMBE voice codec helper for openmanetd
  URL:=https://github.com/DVMProject/dvmvocoder
  DEPENDS:=+libstdcpp
endef

define Package/imbe-vocoder/description
A small stdin/stdout program that encodes and decodes 88-bit P25 IMBE
voice frames using dvmvocoder. openmanetd runs one instance per audio
stream instead of linking the GPL-2.0-only vocoder library.
endef

define Build/Prepare
	$(call Build/Prepare/Default)
	$(CP) ./src/* $(PKG_BUILD_DIR)/
endef

define Package/imbe-vocoder/install
	$(INSTALL_DIR) $(1)/usr/bin
	$(INSTALL_BIN) $(PKG_INSTALL_DIR)/usr/bin/imbe-vocoder $(1)/usr/bin/
endef

$(eval $(call BuildPackage,imbe-vocoder))
