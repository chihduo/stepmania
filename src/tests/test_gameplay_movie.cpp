// Exercise the normal gameplay decoder with the bundled Xvid/B-frame fixture.
#include "global.h"
#include "LuaManager.h"
#include "RageFileManager.h"
#include "RageLog.h"
#include "RageThreads.h"
#include "RageUtil.h"
#include "arch/ArchHooks/ArchHooks.h"
#include "arch/MovieTexture/MovieTexture_FFMpeg.h"
#include <cassert>
#include <cstdio>

int main(int argc, char** argv)
{
	assert(argc == 2);
	RageThreadRegister thread("Gameplay movie test");
	SetCommandlineArguments(argc, argv);
	HOOKS = ArchHooks::Create();
	HOOKS->Init();
	LUA = new LuaManager;
	FILEMAN = new RageFileManager(argv[0]);
	FILEMAN->Mount("dir", argv[1], "/");
	FILEMAN->Mount("dir", Dirname(__FILE__) + "fixtures/", "/movies/");
	LOG = new RageLog;

	const RString movie = "/movies/dashboard-banner.avi";
	for (int stopAfter : {1, 2, 25})
	{
		MovieDecoder_FFMpeg decoder;
		const RString error = decoder.Open(movie);
		if (!error.empty())
		{
			std::fprintf(stderr, "Could not open the MPEG-4 AVI fixture: %s\n", error.c_str());
			return 1;
		}
		// A background can rewind before EOF when the chart seeks.
		assert(decoder.DecodeFrame(-1) == 1);
		decoder.Rewind();
		for (int loop = 0; loop < 2; ++loop)
		{
			assert(decoder.DecodeFrame(-1) == 1);
			assert(decoder.GetTimestamp() == 0);
			int frames = 1;
			int result;
			while ((result = decoder.DecodeFrame(-1)) == 1)
			{
				++frames;
				assert(frames <= 36);
			}
			assert(result == 0 && frames == 36);
			decoder.Rewind();
		}
		// The stage ends with the movie partway through its next loop.
		for (int frame = 0; frame < stopAfter; ++frame)
			assert(decoder.DecodeFrame(-1) == 1);
		decoder.Close();
		assert(decoder.Open(movie).empty());
		assert(decoder.DecodeFrame(-1) == 1);
		// MovieTexture also closes explicitly before destroying its decoder.
		decoder.Close();
	}
	SAFE_DELETE(LOG);
	SAFE_DELETE(FILEMAN);
	SAFE_DELETE(LUA);
	SAFE_DELETE(HOOKS);
	std::puts("Gameplay movie rewind and partial-close regression passed.");
}
