#include <lib/base/ebase.h>
#include <lib/gdi/grc.h>
#ifdef HAVE_FRAMEBUFFER_INIT_TEST
#include <lib/gdi/gfbdc.h>
#endif

#include <atomic>
#include <cassert>
#include <cstdlib>
#include <stdexcept>
#include <thread>
#include <vector>

void testGlyphDispatch(const char *fontPath);
void testFontAtlas();
#ifdef ENABLE_GLES_SHADERS
void testGlesShader();
void testEglContext();
void testEglTextPipeline(gRC &rc, const char *fontPath);
void testEglDC(gRC &rc, const char *fontPath);
#endif
#ifdef ENABLE_EGL_NATIVE_TESTS
void testEglNative(gRC &rc);
#endif

class TestDC : public gDC
{
public:
	bool discard = false;
	int calls = 0;

	void exec(const gOpcode *opcode) override
	{
		++calls;
		if (discard)
			discardOpcode(opcode);
		else
			gDC::exec(opcode);
	}
};

#ifdef HAVE_FRAMEBUFFER_INIT_TEST
class AlternativeMainDC : public gMainDC
{
public:
	void setResolution(int, int, int) override {}
};

static void testFramebufferInit()
{
	ePtr<AlternativeMainDC> alternative = new AlternativeMainDC;
	{
		// Run the same framebuffer initializer at the current test runlevel.
		gFBDCAutoInit init(-1);
		ePtr<gMainDC> active;
		assert(gMainDC::getInstance(active) == 0 && active.operator->() == alternative.operator->());
	}
	ePtr<gMainDC> active;
	assert(gMainDC::getInstance(active) == 0 && active.operator->() == alternative.operator->());
	active = nullptr;
	alternative = nullptr;
	assert(gMainDC::getInstance(active) != 0);
}
#endif

int main(int argc, char **argv)
{
	assert(argc == 2);
#ifdef HAVE_FRAMEBUFFER_INIT_TEST
	testFramebufferInit();
#endif
	eApplication app;
	ePtr<gRC> rc = new gRC;
	ePtr<TestDC> dc = new TestDC;
	const pthread_t caller = pthread_self();
	pthread_t renderer;
	int value = 0;

	rc->invoke([&]() {
		renderer = pthread_self();
		assert(!pthread_equal(caller, renderer));
		value = 1;
		rc->invoke([&]() {
			assert(pthread_equal(renderer, pthread_self()));
			value = 2;
		});
	});
	assert(value == 2);

	rc->invoke([&]() {
		assert(pthread_equal(renderer, pthread_self()));
		value = 3;
	}, dc);
	assert(value == 3 && dc->calls == 1);

	dc->discard = true;
	rc->invoke([&]() { value = 4; }, dc);
	assert(value == 4 && dc->calls == 2);

	dc->discard = false;
	gOpcode flush;
	flush.opcode = gOpcode::flush;
	flush.dc = dc.grabRef();
	rc->submit(flush);
	rc->invoke([&]() { assert(dc->calls == 3); });

	bool caught = false;
	try
	{
		rc->invoke([]() { throw std::runtime_error("test"); });
	}
	catch (const std::runtime_error &)
	{
		caught = true;
	}
	assert(caught);

	std::atomic<int> count{0};
	std::vector<std::thread> threads;
	for (int i = 0; i < 4; ++i)
		threads.emplace_back([&]() {
			for (int j = 0; j < 20; ++j)
				rc->invoke([&]() { ++count; });
		});
	for (auto &thread : threads)
		thread.join();
	assert(count == 80);
#ifdef ENABLE_GLES_SHADERS
	rc->invoke([]() { testEglContext(); });
	testEglDC(*rc, argv[1]);
	testEglTextPipeline(*rc, argv[1]);
#endif
#ifdef ENABLE_EGL_NATIVE_TESTS
	if (std::getenv("E2EGL_TEST_NATIVE_WINDOW"))
		testEglNative(*rc);
#endif
	rc = nullptr;
	testGlyphDispatch(argv[1]);
	testFontAtlas();
#ifdef ENABLE_GLES_SHADERS
	testGlesShader();
#endif
	return 0;
}
