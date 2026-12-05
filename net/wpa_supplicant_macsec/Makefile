include $(TOPDIR)/rules.mk

PKG_NAME:=wpa_supplicant_macsec
PKG_RELEASE:=2

# Same upstream hostap commit as OpenWrt 24.10's package/network/services/hostapd,
# built without OpenWrt's wpad patch set: only the wired MACsec driver is needed.
PKG_SOURCE_URL:=https://w1.fi/hostap.git
PKG_SOURCE_PROTO:=git
PKG_SOURCE_DATE:=2024-09-15
PKG_SOURCE_VERSION:=5ace39b0a4cdbe18ddbc4e18f80ee3876233c20b
PKG_MIRROR_HASH:=4f5c6e2bfab2716fb046cb2a9f0f5489e738b74d5fa18ffc1e57aeb26bb2e2c5

PKG_MAINTAINER:=OpenMANET
PKG_LICENSE:=BSD-3-Clause
PKG_CPE_ID:=cpe:/a:w1.fi:hostapd

PKG_BUILD_PARALLEL:=1
PKG_ASLR_PIE_REGULAR:=1
PKG_BUILD_FLAGS:=gc-sections lto

include $(INCLUDE_DIR)/package.mk

# Separate binary names (wpa_supplicant_macsec, wpa_cli_macsec) so this package
# never clashes with wpad-openssl or the Morse wpa_supplicant_s1g.
define Package/wpa_supplicant_macsec
  SECTION:=net
  CATEGORY:=Network
  TITLE:=wpa_supplicant for MACsec group keying (MKA, wired driver)
  URL:=https://w1.fi/wpa_supplicant/
  DEPENDS:=+kmod-macsec +libnl-genl +libnl-route +libopenssl
endef

define Package/wpa_supplicant_macsec/description
  wpa_supplicant built only with the macsec_linux driver, for MACsec Key
  Agreement (IEEE 802.1X-2010 MKA) in pre-shared-key mode over bat0.
  Installs as wpa_supplicant_macsec and wpa_cli_macsec.
endef

MACSEC_SUPPLICANT_CONFIG = $(PKG_BUILD_DIR)/wpa_supplicant/.config

define Build/Prepare
	$(call Build/Prepare/Default)
	$(CP) ./files/wpa_supplicant-macsec.config $(MACSEC_SUPPLICANT_CONFIG)
endef

# Staging libnl3 headers first, so the host's /usr/include/libnl3 that
# src/drivers/drivers.mak appends is never picked up.
TARGET_CPPFLAGS := \
	-I$(STAGING_DIR)/usr/include/libnl3 \
	$(TARGET_CPPFLAGS) \
	-D_GNU_SOURCE

TARGET_LDFLAGS += -lnl-3 -lnl-genl-3 -lnl-route-3 -lcrypto -lssl -lrt

define Build/RunMake
	CFLAGS="$(TARGET_CPPFLAGS) $(TARGET_CFLAGS)" \
	$(MAKE) $(PKG_JOBS) -C $(PKG_BUILD_DIR)/$(1) \
		$(TARGET_CONFIGURE_OPTS) \
		LIBS="$(TARGET_LDFLAGS)" \
		LIBS_c="$(TARGET_LDFLAGS)" \
		AR="$(TARGET_CROSS)gcc-ar" \
		BCHECK= \
		$(2)
endef

define Build/Compile
	+$(call Build/RunMake,wpa_supplicant,wpa_supplicant wpa_cli)
endef

define Package/wpa_supplicant_macsec/install
	$(INSTALL_DIR) $(1)/usr/sbin
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/wpa_supplicant/wpa_supplicant $(1)/usr/sbin/wpa_supplicant_macsec
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/wpa_supplicant/wpa_cli $(1)/usr/sbin/wpa_cli_macsec
	$(INSTALL_DIR) $(1)/etc/init.d
	$(INSTALL_BIN) ./files/openmanet-macsec.init $(1)/etc/init.d/openmanet-macsec
endef

$(eval $(call BuildPackage,wpa_supplicant_macsec))
