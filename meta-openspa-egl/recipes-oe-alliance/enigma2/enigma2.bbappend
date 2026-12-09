# Experimental OpenSPA Duo 4K build; other distributions and machines are unchanged.
ENIGMA2_URI:openspa:vuduo4k = "git://github.com/norhap/dvbapp2;protocol=https;branch=egl-next"
SRCREV:openspa:vuduo4k = "f1e205497c41c5765f3670e204ac38802ec34453"

DEPENDS:append:openspa:vuduo4k = " harfbuzz virtual/egl virtual/libgles2"
EXTRA_OECONF:append:openspa:vuduo4k = " --enable-gles-shaders --enable-vuplus-egl-provider"

# Used only when the OE recipe requests its uianimation patch.
FILESEXTRAPATHS:prepend:openspa:vuduo4k := "${THISDIR}/files:"
