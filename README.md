## Our buildserver is currently running on: ##

> Ubuntu 24.04.4 (GNU/Linux 6.8.0-111-generic x86_64)

## minimum hardware requirement : ##

> RAM:  16GB
> 
> SWAP: 8GB
> 
> CPU: CPU: Multi-Core/Multi-Threaded
>
> Storage: 250 GB free for a single build; 500 GB+ for multi-builds

## openSPA 8.x is build using oe-alliance build-environment and several git repositories: ##

> [https://github.com/oe-alliance/oe-alliance-core/tree/5.5.1](https://github.com/oe-alliance/oe-alliance-core/tree/5.5.1 "OE-Alliance")
> 
> [https://github.com/openspa/dvbapp2/tree/master](https://github.com/openspa/dvbapp2/tree/master "OpenSPA E2") based on [https://github.com/openatv/enigma2](https://github.com/openatv/enigma2 "openATV E2")
> 
> [https://github.com/openspa/MetrixHD](https://github.com/openspa/MetrixHD/tree/py3 "OpenSPA Skin")

> and a lot more...


----------

## Experimental GLES shader checks ##

The `egl-next` branch can compile the experimental GLES2 text, basic drawing and texture shaders with
`--enable-gles-shaders` (requires the `egl` and `glesv2` development packages).
It also includes a CPU-surface texture upload helper. Its textures are snapshots;
the caller must manage their lifetime and re-upload after surface changes.
An experimental, render-thread-only cache deduplicates small 8-bit textures by
exact pixel and palette content. Cache IDs are borrowed until the next cache
operation; clear the cache while its GL context is current, or report context
loss after that context is destroyed. It is not connected to the renderer.
An experimental GLES2 context lifecycle is tested on the render thread with a
Mesa pbuffer. It requires exclusive EGL display ownership; native windows and
Vu+ suspend/resume have not been validated.
The checks also send text through the real render queue into a test-only GLES
DC, atlas and texture cache, comparing glyph coverage with framebuffer output.
This coverage comparison does not establish full GPU visual equivalence.
An experimental CPU-drawn `gEGLDC` presents a 32-bit pixmap through EGL and
tests suspension and restart with a pbuffer. It is not a main DC and is never
selected automatically; it is not the accelerated openATV backend. Its optional
fallback presenter is tested with a CPU pixmap and a simulated destination:
EGL and the native window must close before fallback begins. Failed cleanup or
presentation suspends drawing until an explicit render-thread retry succeeds.
Drawing commands submitted while suspended are discarded, so callers must
request a full redraw after recovery.
The experimental `gEGLPresenter` is separate from the drawing DC and can
present a pixmap rendered by an existing DC, without replaying its commands.
This alone does not integrate framebuffer pages, external clients or animations.
For a diagnostic build with `--enable-gles-shaders`, setting
`OPENSPA_EGL_DIAGNOSTICS=1` in the Enigma2 process environment logs the EGL
context, display, surfaces and API on the render thread at startup and around
the first normal Vu+ flush and the first four active animation flushes. These
queries do not create an EGL context or change the renderer. A context on
another thread is not detected.
There is no framebuffer presenter or application-level selection yet; Vu+
animations and graphics handover remain unimplemented.
Framebuffer initialization now skips creating a second main DC if another
backend was already initialized, as in openATV. The current build does not
initialize an alternative backend, so this does not enable EGL selection.
The optional `--enable-egl-native-tests` adds X11 window lifecycle tests; the
CI runs them with Xvfb and Mesa. A separate mock NXPL test exercises the Vu+
window provider's resource lifecycle, not its proprietary ABI or hardware.
`--enable-vuplus-egl-provider` additionally builds that provider with the
NXPL, EGL and GLES2 development libraries and requires `--enable-gles-shaders`.
For SDKs without pkg-config files, configure checks the libraries directly.
It does not select the provider for display. Unlike openATV, it does not clear the legacy framebuffer;
graphics handover is not yet implemented. Suspend the provider only after closing
EGL, and keep it alive across suspend/resume. Following openATV, NXPL teardown is
disabled by default; `E2EGL_VUPLUS_RELEASE_NXPL=1` enables unregistering, and
`E2EGL_VUPLUS_UNINIT_NEXUS=1` additionally enables Nexus client uninitialization.
Those teardown options are unverified on hardware and can cause shutdown crashes.
After building, `make -C main check` runs headless Mesa software-rendering
tests. This option does **not** enable an EGL renderer or configure an OE-Alliance
image build; framebuffer remains the active renderer.

For an isolated OE-Alliance **6.0** OpenSPA `vuduo4k` build, the external
`meta-oe/recipes-oe-alliance/enigma2/enigma2.bb` uses `ENIGMA2_URI`, not this
repository's development recipe. A shareable test layer and instructions are
available in [meta-openspa-egl](meta-openspa-egl/README.md). Alternatively, in a separate build directory's
`conf/local.conf`, an experimental override can be configured as follows:

```
ENIGMA2_URI:pn-enigma2:vuduo4k = "git://github.com/norhap/dvbapp2;protocol=https;branch=egl-next"
SRCREV:pn-enigma2:vuduo4k = "<full commit SHA from egl-next>"
DEPENDS:append:pn-enigma2:vuduo4k = " virtual/egl virtual/libgles2"
EXTRA_OECONF:append:pn-enigma2:vuduo4k = " --enable-gles-shaders --enable-vuplus-egl-provider"
```

Set the build's distro to `openspa` and machine to `vuduo4k`. Keep
`ENABLE_E2EGL` disabled and ensure `MACHINE_FEATURES` does not contain `e2egl`:
this branch does not implement OE 6.0's `--with-egl` renderer. Inspect the
effective variables with `bitbake -e enigma2`, then try
`bitbake -c compile enigma2` before building any image. This configuration has
not yet been verified with BitBake or the real Vu+ toolchain; it does not
enable EGL presentation and should not be used for a production image.

# Building Instructions #

1 - Install packages on your buildserver

    sudo apt-get install -y python3-html5lib autoconf automake bison bzip2 chrpath cmake coreutils cpio curl cvs debianutils default-jre default-jre-headless diffstat flex g++ gawk gcc gcc-12 gcc-multilib g++-multilib gettext git gzip help2man info iputils-ping java-common libc6-dev libc6-dev-i386 libglib2.0-dev libncurses-dev libperl4-corelibs-perl libproc-processtable-perl libsdl1.2-dev libserf-dev libtool libxml2-utils make ncurses-bin patch perl pkg-config psmisc python3 python3-git python3-jinja2 python3-pexpect python3-pip python3-setuptools quilt socat sshpass subversion tar texi2html texinfo unzip wget xsltproc xterm xz-utils zip zlib1g-dev zstd fakeroot lz4 git-lfs ccache
    
----------
2 - Set python3 as preferred provider for python

    sudo update-alternatives --install /usr/bin/python python /usr/bin/python2 1
    sudo update-alternatives --install /usr/bin/python python /usr/bin/python3 2
    sudo update-alternatives --config python
    select python3
    
----------    
3 - Set your shell to /bin/bash.

    sudo ln -sf /bin/bash /bin/sh

----------
4 - modify max_user_watches

    echo fs.inotify.max_user_watches=524288 | sudo tee -a /etc/sysctl.conf

    sudo sysctl -n -w fs.inotify.max_user_watches=524288

----------
5 - Modify AppArmor config.

    echo 'kernel.apparmor_restrict_unprivileged_userns=0' | sudo tee /etc/sysctl.d/60-apparmor-namespace.conf > /dev/null && sudo sysctl --system

    sudo sysctl -w kernel.apparmor_restrict_unprivileged_userns=0

----------
6 - Add user openspabuilder

    sudo adduser openspabuilder

----------
7 - Switch to user openspabuilder

    su - openspabuilder

----------
8 - Add your git user and email

    git config --global user.email "you@example.com"

    git config --global user.name "Your Name"

----------
9 - Create folder openspa8.x

    mkdir -p ~/openspa8.x

----------
10 - Switch to folder openspa8.x

    cd openspa8.x

----------
11 - Clone oe-alliance git

    git clone git://github.com/oe-alliance/build-enviroment.git -b 5.5.1

----------
12 - Switch to folder build-enviroment

    cd build-enviroment

----------
13 - Update build-enviroment

    make update

----------
14 - Finally you can start building a image

* Build an image with feed (build time 5-12h)

      MACHINE=zgemmah9combo DISTRO=openspa DISTRO_TYPE=release make image

* Build an image without feed (build time 1-2h)

      MACHINE=zgemmah9combo DISTRO=openspa DISTRO_TYPE=release make enigma2-image

* Build the feeds

      MACHINE=zgemmah9combo DISTRO=openspa DISTRO_TYPE=release make feeds

* Build specific packages

      MACHINE=zgemmah9combo DISTRO=openspa DISTRO_TYPE=release make init

      cd builds/openspa/release/zgemmah9combo/

      source env.source

      bitbake nfs-utils rpcbind ...

----------
