// Real serializer/filesystem and an in-memory GitHub API. Never contacts GitHub.
#include "global.h"
#include "DashboardSync.h"
#include "ActorUtil.h"
#include "CryptManager.h"
#include "LuaManager.h"
#include "Preference.h"
#include "RageFile.h"
#include "RageFileManager.h"
#include "RageLog.h"
#include "RageThreads.h"
#include "RageSurface.h"
#include "RageSurface_Load.h"
#include "RageSurface_Save_PNG.h"
#include "RageSurfaceUtils_Zoom.h"
#include "RageSurfaceUtils.h"
#include "SongCacheIndex.h"
#include "RageUtil.h"
#include "XmlFile.h"
#include "XmlFileUtil.h"
#include "arch/ArchHooks/ArchHooks.h"
#include <cassert>
#include <iostream>
#include <fstream>
#include <stdexcept>
using namespace Dashboard;
static Json::Value parse(const RString& s) { Json::Value v;Json::Reader r;assert(r.parse(s,v));return v; }
static RString json(const Json::Value& v) { return Json::FastWriter().write(v); }
static RString gitHash(const RString& s) { RString prefix="blob "+std::to_string(s.size());prefix.push_back('\0');return BinaryToHex(CryptManager::GetSHA1ForString(prefix+s)); }
static void write(const RString& path,const RString& value) { RageFile f;assert(f.Open(path,RageFile::WRITE));assert(f.Write(value)==int(value.size())); }
static RString read(const RString& path) { RageFile f;assert(f.Open(path,RageFile::READ));RString s;assert(f.Read(s,f.GetFileSize())==f.GetFileSize());return s; }
struct GitHub
{
	RString head; int serial=0,commitsMade=0,dispatches=0; bool conflict=false,failDispatch=false,deny=false;
	std::map<RString,std::map<RString,RString>> trees;
	std::map<RString,RString> commits,blobs;
	Response operator()(const RString& method,const RString& path,const RString& body)
	{
		Response out;out.code=200;Json::Value v;
		if(deny) { out.code=401;return out; }
		RString p=path.substr(RString("/repos/test/dashboard").size());
		Json::Value data=body.empty()?Json::Value():parse(body);
		if(method=="GET" && p=="/git/ref/heads/dashboard-data") { if(head.empty()) out.code=404; else v["object"]["sha"]=head; }
		else if(method=="GET" && p.find("/git/commits/")==0) v["tree"]["sha"]=commits.at(p.substr(13));
		else if(method=="GET" && p.find("/git/trees/")==0)
		{
			RString id=p.substr(11);id=id.substr(0,id.find('?'));v["truncated"]=false;
			v["tree"]=Json::Value(Json::arrayValue);
			for(auto f:trees.at(id)) { Json::Value e;e["path"]=f.first;e["sha"]=f.second;e["type"]="blob";v["tree"].append(e); }
		}
		else if(method=="GET" && p.find("/git/blobs/")==0) v["content"]=Base64(blobs.at(p.substr(11)));
		else if(method=="POST" && p=="/git/trees")
		{
			std::map<RString,RString> tree;
			if(data.isMember("base_tree")) tree=trees.at(data["base_tree"].asString());
			for(const auto& e:data["tree"])
			{
				RString hash=e["sha"].asString();
				if(e.isMember("content")) { RString content=e["content"].asString();hash=gitHash(content);blobs[hash]=content; }
				tree[e["path"].asString()]=hash;
			}
			RString id="tree"+std::to_string(++serial);trees[id]=tree;v["sha"]=id;out.code=201;
		}
		else if(method=="POST" && p=="/git/blobs") { RString content=data["content"].asString(),hash=gitHash(content);blobs[hash]=content;v["sha"]=hash;out.code=201; }
		else if(method=="POST" && p=="/git/commits") { RString id="commit"+std::to_string(++serial);commits[id]=data["tree"].asString();v["sha"]=id;++commitsMade;out.code=201; }
		else if((method=="POST" && p=="/git/refs") || (method=="PATCH" && p=="/git/refs/heads/dashboard-data"))
		{
			assert(!data.get("force",false).asBool());
			if(conflict) { conflict=false;out.code=409;return out; }
			head=data["sha"].asString();
		}
		else if(method=="POST" && p=="/dispatches") { ++dispatches;assert(data["client_payload"]["data_revision"].asString()==head);out.code=failDispatch?503:204; }
		else { std::cerr<<method<<" "<<p<<std::endl;assert(false); }
		out.body=json(v);return out;
	}
};
int main(int argc,char** argv)
{
	assert(argc==2);RageThreadRegister reg("Dashboard test");SetCommandlineArguments(argc,argv);
	HOOKS=ArchHooks::Create();HOOKS->Init();LUA=new LuaManager;
	FILEMAN=new RageFileManager(argv[0]);FILEMAN->Mount("dir",argv[1],"/");LOG=new RageLog;LOG->SetLogToDisk(false);CRYPTMAN=new CryptManager;ActorUtil::InitFileTypeLists();
	// Missing setup must give actionable errors rather than silently ignoring a selection.
	Settings links; links.repository="test/dashboard";
	assert(WebURL(links,false)=="https://test.github.io/dashboard/");
	assert(WebURL(links,true)=="https://github.com/test/dashboard/actions/workflows/dashboard-sync.yml");
	for(const RString& invalid:{RString(),RString("test"),RString("https://github.com/test/dashboard"),RString("test/dashboard/extra"),RString("test/dashboard?query")})
	{
		links.repository=invalid;
		for(bool buildLog:{false,true})
		{
			bool rejected=false;
			try { WebURL(links,buildLog); }
			catch(const std::exception& e) { rejected=RString(e.what()).find("DashboardRepository=")!=RString::npos; }
			assert(rejected);
		}
	}
	{
		Job job;
		assert(!job.Start() && !job.Busy());
		assert(job.Status().find("DashboardEnabled=1")!=RString::npos);
		assert(job.GetStatus().kind==StatusKind::Error);
		IPreference::GetPreferenceByName("DashboardEnabled")->FromString("1");
		assert(!job.Start() && !job.Busy());
		assert(job.Status().find("DashboardRepository=")!=RString::npos);
		assert(job.GetStatus().kind==StatusKind::Error);
		IPreference::GetPreferenceByName("DashboardEnabled")->LoadDefault();
	}
	for(const RString& s:{RString(),RString("a"),RString("ab"),RString("abc"),RString("\0\xff",2)}) assert(Unbase64(Base64(s))==s);
	assert(Hash("abc")=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	XNode original;RString error;
	XmlFileUtil::Load(&original,"<Stats><GeneralData><Guid>0123456789abcdef</Guid><NumTotalSongsPlayed>2</NumTotalSongsPlayed><DisplayName>A &amp; B \xf0\x9f\x8e\xb5 \xff</DisplayName><Secret>password</Secret></GeneralData><UserTable><key>private</key></UserTable><SongScores><Song Dir=\"Songs/Test/Song/\"><Steps StepsType=\"dance-single\" Difficulty=\"Hard\"><HighScoreList><NumTimesPlayed>2</NumTimesPlayed></HighScoreList></Steps></Song></SongScores></Stats>",error);
	RString sanitized=Sanitize(original);assert(utf8_is_valid(sanitized));assert(sanitized.find("\xf0\x9f\x8e\xb5")!=RString::npos);assert(sanitized.find("A &amp; B")!=RString::npos);assert(sanitized.find("password")==RString::npos && sanitized.find("UserTable")==RString::npos);
	Snapshot s;s.settings.enabled=true;s.settings.repository="test/dashboard";s.settings.branch="dashboard-data";s.settings.profile="local:00000000";s.settings.credential="test";
	s.guid="0123456789abcdef";s.name="Player";s.stats=sanitized;
	RString event="<Stats><RecentSongScores><HighScoreForASongAndSteps><Song Dir=\"Songs/Test/Song/\"/><Steps StepsType=\"dance-single\" Difficulty=\"Hard\"/><HighScore><Guid>one</Guid><PlayerGuid>0123456789abcdef</PlayerGuid><DateTime>2026-11-12 12:00:00</DateTime><Score>123</Score><Name>private</Name></HighScore></HighScoreForASongAndSteps></RecentSongScores></Stats>";
	write("/Save/Upload/one.xml",event);write("/Save/Upload/copy.xml",event);
	RString other=event;other.Replace("0123456789abcdef","ffffffffffffffff");write("/Save/Upload/other.xml",other);
    write("/Save/test-banner.png",Unbase64("iVBORw0KGgoAAAANSUhEUgAAACAAAAAICAIAAAAX52r4AAAAGUlEQVR4nGP8f+A0Ay0BE01NH7Vg1AKqAADJIQKaMYnVZAAAAABJRU5ErkJggg=="));
	SongExport song;
	song.metadata["dir"]="Songs/Test/Song/"; song.metadata["title"]="Example"; song.metadata["artist"]="Artist";
	song.metadata["charts"]=Json::Value(Json::arrayValue); song.banner="/Save/test-banner.png";
	s.songs.push_back(song);
	s.logs={"/Save/Upload/one.xml","/Save/Upload/copy.xml","/Save/Upload/other.xml"};
	std::atomic<bool> cancel(false);auto progress=[](const RString&){};
	// The shipped splash uses an older sRGB profile also found on song artwork.
	FILEMAN->Mount("dir",Dirname(__FILE__)+"../../Data/","/dashboard-png-test/");
	LOG->SetLogToDisk(true);
	{
		std::unique_ptr<RageSurface> image(RageSurfaceUtils::LoadFile("/dashboard-png-test/splash.png",error));
		assert(image);
		// Three grayscale pixels. Only the first matches the source transparency key.
		for(const char* sample : {
			"iVBORw0KGgoAAAANSUhEUgAAAAMAAAABEAAAAABuG5crAAAAAnRSTlMSNC/TSV4AAAAPSURBVHicYxAyETL9/x8ABVsCjLpUrRwAAAAASUVORK5CYII=",  // 16-bit samples; the first two have the same high byte.
			"iVBORw0KGgoAAAANSUhEUgAAAAMAAAABBAAAAAD7e6ZpAAAAAnRSTlMAA++anIIAAAALSURBVHicYzD5AAABWwElaNA3twAAAABJRU5ErkJggg=="   // 4-bit samples before grayscale expansion.
		})
		{
			write("/Save/gray-key.png",Unbase64(sample));
			image.reset(RageSurfaceUtils::LoadFile("/Save/gray-key.png",error));
			assert(image && image->w==3 && image->h==1 && image->fmt.BytesPerPixel==4);
			assert(image->pixels[3]==0 && image->pixels[7]==255 && image->pixels[11]==255);
		}
	}
	Export(s,progress,cancel);
	const RString diagnostic=read("/Logs/log.txt"); // Read while the writer is open and normal flushing is off.
	if(diagnostic.find("warning: iCCP")!=RString::npos)
		assert(diagnostic.find("loading \"/dashboard-png-test/splash.png\": warning: iCCP")!=RString::npos);
	assert(diagnostic.find("Preparing song artwork: 1 / 1 - Songs/Test/Song/")!=RString::npos);
	assert(diagnostic.find("Dashboard artwork: reading banner \"/Save/test-banner.png\"")!=RString::npos);
	assert(diagnostic.find("Dashboard artwork complete: 1 ready")!=RString::npos);
	LOG->SetLogToDisk(false);
	assert(s.files.size()==5); // snapshot, single unique play, manifest, metadata, banner
	assert(s.artwork.complete && s.artwork.ready==1 && s.artwork.fallback==0 && s.artwork.missing==0);
	assert(!s.artwork.uploadCompared && s.artwork.Text().find("uploaded")==RString::npos);
	assert(parse(read("/Save/Dashboard/pending.json"))["artwork"]["ready"].asUInt()==1);
    assert(s.files.count("profiles/"+s.guid+"/songs/"+Hash("Songs/Test/Song/")+".json"));
	RString eventPath="profiles/"+s.guid+"/events/"+Hash("one")+".xml";
	assert(read(s.files.at(eventPath)).find("private")==RString::npos);
    if(const char* target=std::getenv("DASHBOARD_CONTRACT_EXPORT"))
    {
        Json::Value fixture;
        for(const auto& f:s.files) fixture[f.first]=read(f.second);
        std::ofstream output(target); output<<json(fixture);assert(output.good());
    }
	GitHub server;Request req=[&](const RString& m,const RString& p,const RString& b){return server(m,p,b);};
	RString first=Publish(s,req,progress,cancel);assert(!first.empty());assert(server.commitsMade==1 && server.dispatches==1);
	assert(s.artwork.uploadCompared && s.artwork.uploaded==1);
	assert(s.artwork.Text().find("New image files uploaded: 1.")!=RString::npos);
	assert(parse(read("/Save/Dashboard/last-upload.json"))["image_files_uploaded"].asUInt()==1);
	assert(Publish(s,req,progress,cancel)==first);assert(server.commitsMade==1 && server.dispatches==2);
	assert(s.artwork.uploadCompared && s.artwork.uploaded==0);
	server.failDispatch=true;bool caught=false;try { Publish(s,req,progress,cancel); } catch(const std::exception&) { caught=true; }assert(caught);
	server.failDispatch=false;Publish(s,req,progress,cancel);assert(server.commitsMade==1);
	// A new record and ref conflict must preserve the original record.
	RString secondPath="profiles/"+s.guid+"/events/"+Hash("two")+".xml";
	event.Replace("<Guid>one", "<Guid>two");write("/Save/second.xml",event);s.files[secondPath]="/Save/second.xml";
	server.conflict=true;Publish(s,req,progress,cancel);auto tree=server.trees.at(server.commits.at(server.head));assert(tree.count(eventPath) && tree.count(secondPath));
	// A confirmed publication with no changed data does not trigger another build.
    Json::Value published=parse(read("/Save/Dashboard/last-upload.json"));published["published"]=true;published["published_at"]="2026-11-12T12:00:00Z";
    write("/Save/Dashboard/last-upload.json",json(published));int dispatched=server.dispatches;
    assert(Publish(s,req,progress,cancel).empty() && server.dispatches==dispatched);
    // Regression and changed event IDs must fail before updating a branch.
	RString head=server.head,stats=s.stats;s.stats.Replace("<NumTotalSongsPlayed>2", "<NumTotalSongsPlayed>1");
	caught=false;try { Publish(s,req,progress,cancel); } catch(const std::exception&) { caught=true; }assert(caught && server.head==head);s.stats=stats;
	write("/Save/second.xml",event+" ");caught=false;try { Publish(s,req,progress,cancel); } catch(const std::exception&) { caught=true; }assert(caught && server.head==head);
	server.deny=true;caught=false;try { Publish(s,req,progress,cancel); } catch(const std::exception&) { caught=true; }assert(caught && server.head==head);server.deny=false;
	cancel=true;caught=false;try { Publish(s,req,progress,cancel); } catch(const std::exception&) { caught=true; }assert(caught && server.head==head);
	// A banner can survive only in the engine's singular Cache/Banner directory.
	// Use a fresh profile so an earlier export cannot hide a failed cache lookup.
	{
		Snapshot cached=s;cached.files.clear();cached.logs.clear();cached.guid="abcdef0123456789";
		cached.stats.Replace(s.guid,cached.guid);cached.songs.clear();
		SongExport item=song;item.banner="/Songs/Test/Song/cache-only.png";
		cached.songs.push_back(item);
		RString loadError;
		std::unique_ptr<RageSurface> surface(RageSurfaceUtils::LoadFile("/Save/test-banner.png",loadError));
		assert(surface && loadError.empty());
		assert(!FILEMAN->IsAFile(item.banner));
		assert(RageSurfaceUtils::SaveSurface(surface.get(),SongCacheIndex::GetCacheFilePath("Banner",item.banner)));
		cancel=false;Export(cached,progress,cancel);
		RString path="profiles/"+cached.guid+"/songs/"+Hash("Songs/Test/Song/")+".json";
		RString banner=parse(read(cached.files.at(path)))["banner"].asString();
		assert(!banner.empty());
		RString envelope=banner.substr(0,banner.size()-4)+".json";
		assert(cached.files.count(envelope));
		assert(!Unbase64(parse(read(cached.files.at(envelope)))["png_base64"].asString()).empty());
	}
	// Fresh packs without dedicated banners still export artwork. Distinct image
	// dimensions verify the selected pixels as well as the diagnostic category.
	{
		auto makeImage=[&](const RString& path,int w,int h) {
			RString error;
			RageSurface* image=RageSurfaceUtils::LoadFile("/Save/test-banner.png",error);
			assert(image); RageSurfaceUtils::Zoom(image,w,h);
			RageFile output; assert(output.Open(path,RageFile::WRITE));
			assert(RageSurfaceUtils::SavePNG(image,output,error)); assert(output.Flush()==0);
			output.Close(); delete image;
		};
		makeImage("/Save/jacket.png",80,80); makeImage("/Save/background.png",640,480);
		makeImage("/Save/pack.png",128,64); write("/Save/broken.png","not an image");
		write("/Save/movie.avi","movie source must never be uploaded");
		Snapshot fallback=s; fallback.files.clear(); fallback.logs.clear();
		fallback.guid="fallback01234567"; fallback.stats.Replace(s.guid,fallback.guid);
		fallback.songs.clear();
		fallback.unavailableSongs={"Songs/Removed Pack/Old Song/"};
		auto item=[&](const RString& name,const RString& banner,const RString& jacket,
			const RString& background,const RString& pack) {
			SongExport value=song;
			value.metadata["dir"]=(pack.empty() ? RString("Songs/No Group Art/") : RString("Songs/New Pack/"))+name+"/";
			value.banner=banner; value.jacket=jacket; value.background=background; value.packBanner=pack;
			fallback.songs.push_back(value);
		};
		item("Banner","/Save/test-banner.png","/Save/jacket.png","/Save/background.png","/Save/pack.png");
		item("Jacket","/Save/broken.png","/Save/jacket.png","/Save/background.png","/Save/pack.png");
		item("Background","/Save/missing.png","/Save/broken.png","/Save/background.png","/Save/pack.png");
		item("Pack","/Save/movie.avi","","/Save/movie.avi","/Save/pack.png");
		item("Missing","/Save/broken.png","/Save/missing.png","/Save/movie.avi","");
		item("Empty","","","","");
		item("Retain","/Save/test-banner.png","","","");
		item("CachedMovie","/Songs/Test/Song/cache-only.avi","/Save/jacket.png","","");
		item("CacheJacket","","/Songs/Test/Song/cache-only-jacket.png","","");
#ifdef HAVE_FFMPEG
		FILEMAN->Mount("dir",Dirname(__FILE__)+"fixtures/","/dashboard-fixtures/");
		item("Video","/dashboard-fixtures/dashboard-banner.mp4","/Save/jacket.png","","");
#endif
		RString error;
		std::unique_ptr<RageSurface> cached(RageSurfaceUtils::LoadFile("/Save/test-banner.png",error));
		assert(RageSurfaceUtils::SaveSurface(cached.get(),SongCacheIndex::GetCacheFilePath("Banner","/Songs/Test/Song/cache-only.avi")));
		assert(RageSurfaceUtils::SaveSurface(cached.get(),SongCacheIndex::GetCacheFilePath("Jacket",fallback.songs[8].jacket)));
		// An incompatible native cache entry should allow the next candidate.
		write(SongCacheIndex::GetCacheFilePath("Banner","/Save/missing.png"),RString(40,'?'));
		cancel=false; Export(fallback,progress,cancel);
		const unsigned total=unsigned(fallback.songs.size());
		if(fallback.artwork.ready!=total-2 || fallback.artwork.fallback!=4 || fallback.artwork.missing!=2)
			std::cerr<<read("/Save/Dashboard/artwork-report.json")<<std::endl;
		assert(fallback.artwork.ready==total-2 && fallback.artwork.fallback==4 && fallback.artwork.missing==2);
		assert(fallback.artwork.unavailable==1 && fallback.artwork.retained==0);
		Json::Value report=parse(read("/Save/Dashboard/artwork-report.json"));
		const char* expected[]={"banner","jacket","background","pack_banner","missing","missing","banner","banner","jacket","banner"};
		const int widths[]={32,80,160,128,0,0,32,32,32,96}, heights[]={8,80,120,64,0,0,8,8,8,36};
		assert(report["songs"].size()==total+1);
		for(unsigned i=0;i<total;++i)
		{
			const auto& detail=report["songs"][i]; assert(detail["result"].asString()==expected[i]);
			RString meta="profiles/"+fallback.guid+"/songs/"+Hash(detail["dir"].asString())+".json";
			RString text=read(fallback.files.at(meta)); assert(text.find("source_")==RString::npos && text.find("/Save/")==RString::npos);
			RString banner=parse(text)["banner"].asString();
			if(i==3)
			{
				assert(banner.empty()); // Pack art never masks a historically published song banner.
				RString packPath="profiles/"+fallback.guid+"/packs/"+Hash("Songs/New Pack/")+".json";
				banner=parse(read(fallback.files.at(packPath)))["banner"].asString();
			}
			if(!widths[i]) { assert(banner.empty()); continue; }
			RString envelope=banner.substr(0,banner.size()-4)+".json";
			RString png=Unbase64(parse(read(fallback.files.at(envelope)))["png_base64"].asString());
			assert(banner=="banners/"+Hash(png)+".png"); write("/Save/decoded.png",png);
			std::unique_ptr<RageSurface> decoded(RageSurfaceUtils::LoadFile("/Save/decoded.png",error));
			assert(decoded && decoded->w==widths[i] && decoded->h==heights[i]);
			if(i==9)
			{
				assert(detail["method"].asString()=="movie_frame");
				const int bpp=decoded->fmt.BytesPerPixel;
				uint32_t pixel=0; memcpy(&pixel,decoded->pixels+10*decoded->pitch+10*bpp,bpp);
				uint8_t r,g,b; decoded->fmt.GetRGB(pixel,&r,&g,&b); assert(b>200 && r<40 && g<40);
			}
		}
		assert(report["songs"][total]["result"].asString()=="song_unavailable");
		assert(!report["songs"][1]["attempts"][0]["reason"].asString().empty());
		for(const auto& file:fallback.files)
		{
			assert(file.first.find("artwork-report")==RString::npos);
			assert(read(file.second).find("movie source must never be uploaded")==RString::npos);
		}
		GitHub images; Request request=[&](const RString& m,const RString& p,const RString& b){return images(m,p,b);};
		images.conflict=true; Publish(fallback,request,progress,cancel);
		assert(fallback.artwork.uploadCompared && fallback.artwork.uploaded==total-5); // Deduplicated, not twice for the ref retry.
		Publish(fallback,request,progress,cancel); assert(fallback.artwork.uploaded==0);
		// A lost/corrupt source retains the old image before a generic fallback.
		fallback.songs[6].banner="/Save/broken.png";
		fallback.songs[6].jacket="/Save/jacket.png";
		fallback.files.clear(); Export(fallback,progress,cancel);
		assert(fallback.artwork.retained==total-2 && fallback.artwork.fallback==4);
		assert(!fallback.artwork.uploadCompared); // A new preparation cannot claim a completed upload.
		report=parse(read("/Save/Dashboard/artwork-report.json"));
		assert(report["songs"][6]["reuse"].asString()=="retained");
		assert(report["songs"][6]["banner"]==report["songs"][0]["banner"]);
		// A new jacket replaces a previously selected pack or background.
		fallback.songs[3].jacket="/Save/jacket.png";
		fallback.songs[2].jacket="/Save/jacket.png";
		// A subsequently installed real banner improves even a retained fallback.
		fallback.songs[1].banner="/Save/test-banner.png";
		fallback.files.clear(); Export(fallback,progress,cancel);
		report=parse(read("/Save/Dashboard/artwork-report.json"));
		assert(report["songs"][1]["result"].asString()=="banner");
		assert(report["songs"][2]["result"].asString()=="jacket");
		assert(report["songs"][3]["result"].asString()=="jacket");
		assert(report["songs"][0]["reuse"].asString()=="unchanged");
		assert(report["songs"][1]["banner"]==report["songs"][0]["banner"]);
	}
	// Cross-language fixture kept outside the temporary test root when requested.
	std::cout<<"PASS: setup/retry feedback, validated browser URLs, export privacy/profile filtering, cached/movie artwork, fallback order, retained images, missing-artwork reports, accepted-image counts, GUID preservation, repeat/dispatch retry, atomic conflicts, regression, auth and cancellation."<<std::endl;
	return 0;
}
