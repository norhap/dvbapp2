AM_CPPFLAGS = \
	-I$(top_srcdir) \
	-I$(top_srcdir)/include \
	-include Python.h \
	-include $(top_builddir)/enigma2_config.h \
	$(FB_INIT_TEST_CPPFLAGS)

AM_CXXFLAGS = \
	$(LIBSDL_CFLAGS) $(EGL_CFLAGS) $(GLES2_CFLAGS) $(EGL_TEST_X11_CFLAGS)

bin_PROGRAMS = enigma2

enigma2_SOURCES = \
	bsod.cpp \
	bsod.h \
	enigma.cpp \
	version_info.cpp \
	version_info.h \
	version.h

enigma2_LDADD_WHOLE = \
	$(top_builddir)/lib/actions/libenigma_actions.a \
	$(top_builddir)/lib/base/libenigma_base.a \
	$(top_builddir)/lib/components/libenigma_components.a \
	$(top_builddir)/lib/driver/libenigma_driver.a \
	$(top_builddir)/lib/mmi/libenigma_mmi.a \
	$(top_builddir)/lib/dvb/libenigma_dvb.a \
	$(top_builddir)/lib/dvb_ci/libenigma_dvb_ci.a \
	$(top_builddir)/lib/gdi/libenigma_gdi.a \
	$(top_builddir)/lib/gui/libenigma_gui.a \
	$(top_builddir)/lib/hbbtv/libenigma_hbbtv.a \
	$(top_builddir)/lib/python/libenigma_python.a \
	$(top_builddir)/lib/nav/libenigma_nav.a \
	$(top_builddir)/lib/network/libenigma_network.a \
	$(top_builddir)/lib/service/libenigma_service.a

enigma2_LDADD = \
	@TUXTXT_LIBS@ \
	@BASE_LIBS@ \
	@LIBGIF_LIBS@ \
	@LIBWEBP_LIBS@ \
	@LIBJPEG_LIBS@ \
	@LIBVUGLES2_LIBS@ \
	@LIBSDL_LIBS@ \
	@LIBXINE_LIBS@ \
	@PTHREAD_LIBS@ \
	@PYTHON_LIBS@ \
	@LIBDDVD_LIBS@ \
	@ALSA_LIBS@ \
	@AVAHI_LIBS@ \
	@LIBHIACCEL_LIBS@ \
	@EGL_LIBS@ \
	@GLES2_LIBS@ \
	@NXPL_LIBS@ \
	@SWSCALE_LIBS@ \
	@LIBATOMIC_LIBS@ \
	-ltuxtxt32bpp -lcrypt -lrt -ldl

enigma2_LDFLAGS = -rdynamic -Wl,--export-dynamic

if HAVE_GIT_DIR
GIT_DIR = $(top_srcdir)/.git
GIT = git --git-dir=$(GIT_DIR)

if HAVE_FAKE_GIT_DIR
ENIGMA2_COMMIT_DATE = `grep '^CommitDate:' $(GIT_DIR)/last_commit_info | cut -d' ' -f2`
ENIGMA2_BRANCH = `cat $(GIT_DIR)/branch`
else
ENIGMA2_COMMIT_DATE = `$(GIT) log --no-color -n 1 --pretty=format:%cd --date=short`
ENIGMA2_BRANCH = `$(GIT) branch --no-color 2>/dev/null | sed -e '/^[^*]/d' -e 's/* \(.*\)/\1/'`
endif
endif

BUILT_SOURCES = version-intermediate.h
.INTERMEDIATE: version-intermediate.h
.PHONY: version-intermediate.h
version-intermediate.h:
	$(AM_V_GEN)touch $@
	-$(AM_V_at)[ -n "$(ENIGMA2_COMMIT_DATE)" ] && echo "#define ENIGMA2_COMMIT_DATE \"$(ENIGMA2_COMMIT_DATE)\"" >> $@
	-$(AM_V_at)[ -n "$(ENIGMA2_BRANCH)" ] && echo "#define ENIGMA2_BRANCH \"$(ENIGMA2_BRANCH)\"" >> $@
	$(AM_V_at)([ -f version.h ] && diff -q version.h $@ >/dev/null) || $(INSTALL_HEADER) $@ version.h

enigma2$(EXEEXT): $(enigma2_OBJECTS) $(enigma2_DEPENDENCIES) $(enigma2_LDADD_WHOLE)
	$(AM_V_CXXLD)$(CXXLD) $(AM_CXXFLAGS) $(CXXFLAGS) $(AM_LDFLAGS) $(LDFLAGS) -o $@ $(enigma2_LDFLAGS) $(enigma2_OBJECTS) \
		-Wl,--whole-archive $(enigma2_LDADD_WHOLE) -Wl,--no-whole-archive $(enigma2_LDADD) $(LIBS)

EXTRA_DIST = test_render_thread.cpp test_glyph_dispatch.cpp test_font_atlas.cpp test_gles_shader.cpp test_gles_texture.cpp test_gles_upload.cpp test_gles_cache.cpp test_egl_context.cpp test_egl_text_pipeline.cpp test_egl_dc.cpp test_egl_native.cpp test_vuplus_provider.cpp
CLEANFILES = test_render_thread.o test_glyph_dispatch.o test_font_atlas.o test_gles_shader.o test_gles_texture.o test_gles_upload.o test_gles_cache.o test_egl_context.o test_egl_text_pipeline.o test_egl_dc.o test_egl_native.o enigma-test.o test_render_thread$(EXEEXT) test_vuplus_provider$(EXEEXT)

if !HAVE_LIBSDL
FB_INIT_TEST_CPPFLAGS = -DHAVE_FRAMEBUFFER_INIT_TEST
endif

if ENABLE_GLES_SHADERS
SHADER_TEST_OBJECTS = test_gles_shader.o test_gles_texture.o test_gles_upload.o test_gles_cache.o test_egl_context.o test_egl_text_pipeline.o test_egl_dc.o
SHADER_TEST_ENV = EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1
VUPLUS_PROVIDER_TEST = test_vuplus_provider$(EXEEXT)
endif

if ENABLE_EGL_NATIVE_TESTS
NATIVE_TEST_OBJECTS = test_egl_native.o
NATIVE_TEST_LIBS = $(EGL_TEST_X11_LIBS)
endif

enigma-test.o: enigma.o
	$(AM_V_GEN)objcopy --redefine-sym main=enigma_app_main $< $@

test_render_thread$(EXEEXT): test_render_thread.o test_glyph_dispatch.o test_font_atlas.o $(SHADER_TEST_OBJECTS) $(NATIVE_TEST_OBJECTS) enigma-test.o bsod.o version_info.o $(enigma2_LDADD_WHOLE)
	$(AM_V_CXXLD)$(CXXLD) $(AM_CXXFLAGS) $(CXXFLAGS) $(AM_LDFLAGS) $(LDFLAGS) -o $@ $(enigma2_LDFLAGS) \
		test_render_thread.o test_glyph_dispatch.o test_font_atlas.o $(SHADER_TEST_OBJECTS) $(NATIVE_TEST_OBJECTS) enigma-test.o bsod.o version_info.o \
		-Wl,--whole-archive $(enigma2_LDADD_WHOLE) -Wl,--no-whole-archive $(enigma2_LDADD) $(NATIVE_TEST_LIBS) $(LIBS)

test_vuplus_provider$(EXEEXT): $(top_srcdir)/main/test_vuplus_provider.cpp $(top_srcdir)/lib/gdi/egl/platform/vuplus/vuplus_window_provider.cpp
	$(AM_V_CXXLD)$(CXXLD) $(AM_CPPFLAGS) $(CPPFLAGS) $(AM_CXXFLAGS) $(CXXFLAGS) $(AM_LDFLAGS) $(LDFLAGS) -o $@ $^

check-local: test_render_thread$(EXEEXT) $(VUPLUS_PROVIDER_TEST)
	$(SHADER_TEST_ENV) timeout 30s ./test_render_thread$(EXEEXT) "$(top_srcdir)/data/fonts/DejaVuSans.ttf"
if ENABLE_GLES_SHADERS
	./test_vuplus_provider$(EXEEXT)
endif
