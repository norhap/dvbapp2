# Experimental OE-Alliance 6.0 OpenSPA Duo 4K build.
ENIGMA2_URI:openspa:vuduo4k = "git://github.com/norhap/dvbapp2;protocol=https;branch=egl-next"
SRCREV:openspa:vuduo4k = "f1e205497c41c5765f3670e204ac38802ec34453"

DEPENDS:append:openspa:vuduo4k = " virtual/egl virtual/libgles2"
EXTRA_OECONF:append:openspa:vuduo4k = " --enable-gles-shaders --enable-vuplus-egl-provider"

python () {
    if (d.getVar("DISTRO") == "openspa" and d.getVar("MACHINE") == "vuduo4k"
            and bb.utils.contains("MACHINE_FEATURES", "e2egl", True, False, d)):
        bb.fatal("meta-openspa-egl requires e2egl to be disabled: this branch does not implement --with-egl or an EGL main renderer")
}
