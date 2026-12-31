#include "shared_util.h"
#include "md5.h"
#include <string>
#include <rapidjson/document.h>
#include <rapidjson/writer.h>
#include <rapidjson/stringbuffer.h>
#include <chrono>
#include <fstream>
#include <algorithm>
#include <mutex>
#include "HashMap.h"

#ifdef ENABLE_CURL
#undef HSPRITE
#include <curl/curl.h>
#endif

#ifdef CLIENT_DLL
#include "hud.h"
#include "cl_util.h"
#include "../common/event_api.h"
#include "effects.h"
#define PRINTERR(fmt, ...) PRINTF(fmt, ##__VA_ARGS__) 
#else
#include "extdll.h"
#include "util.h"
#include "te_effects.h"
#define PRINTERR(fmt, ...) ALERT(at_error, fmt, ##__VA_ARGS__) 
#endif

#if defined(WIN32) || defined(_WIN32)
#include <direct.h>
#include <sys/stat.h>
#define GetCurrentDir _getcwd
#ifdef WIN32
#include <io.h>
#define F_OK 0
#define access _access
#endif
#else
#include <time.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dlfcn.h>
#define GetCurrentDir getcwd
#define GetProcAddress dlsym
#define HMODULE void*
#endif

using namespace std::chrono;

const std::vector<std::string> g_emptyCurlHeaders;
const std::string g_emptyCurlPostData;

HashMap<custom_muzzle_flash_t> g_customMuzzleFlashes;

extern const char* g_stepSoundsSlosh[4];
extern bool is_xash3d_engine;

const char* g_waterSplashSounds[3] = { // ordered for mp_soundvariety
	"water/splash.wav",
	"water/splash2.wav",
	"water/splash3.wav"
};

StringSet g_default_weapon_hud_icon_names = {
	"crosshair",
	"autoaim",
	"zoom",
	"zoom_autoaim",
	"weapon",
	"weapon_s",
	"akimbo",
	"akimbo_s",
	"ammo",
	"ammo2",
};

char* strcpy_safe(char* dest, const char* src, size_t size) {
	if (!src) {
		dest[0] = '\0';
		return dest;
	}
	if (size > 0) {
		size_t i;
		for (i = 0; i < size - 1 && src[i]; i++) {
			dest[i] = src[i];
		}
		dest[i] = '\0';
	}
	return dest;
}

char* strcat_safe(char* dest, const char* src, size_t size) {
	if (!src) {
		return dest;
	}

	size_t dstLen = strlen(dest);
	char* writeDst = dest + dstLen;
	
	if (dstLen > size) {
		return dest;
	}
	size -= dstLen;

	if (size > 0) {
		size_t i;
		for (i = 0; i < size - 1 && src[i]; i++) {
			writeDst[i] = src[i];
		}
		writeDst[i] = '\0';
	}
	return dest;
}

int sprintf_safe(char* dst, int len_dst, const char* format, ...)
{
	if (len_dst <= 0)
	{
		return -1; // this is bad
	}

	va_list v;

	va_start(v, format);

	_vsnprintf(dst, len_dst, format, v);

	va_end(v);

	dst[len_dst - 1] = '\0';

	return 0;
}

uint8_t* UTIL_AppendFileData(const char* fpath, uint8_t* existingData, int& len, bool& overrideDetected) {
	int appendLen;

#ifdef CLIENT_DLL
	// only hash files in valve_downloads/ as that's the only place that can be downloaded to
	uint8_t* appendData = UTIL_LoadFile(fpath, &appendLen);

	const char* gamedir = gEngfuncs.pfnGetGameDirectory();
	const char* expectedPath = UTIL_VarArgs("%s_downloads/%s", gamedir, fpath);
	std::string loadedPath = getGameFilePath(fpath);
	if (expectedPath != loadedPath) {
		overrideDetected = true;
		PRINTF("WARNING: This file prevents data updates (consider deleting):\n    %s\n", loadedPath.c_str());
	}
#else
	uint8_t* appendData = UTIL_LoadFile(fpath, &appendLen);
#endif
	
	if (!appendData) {
		//ALERT(at_console, "Hash file failed to load '%s'\n", fpath);
		return existingData;
	}

	uint8_t* newData = new uint8_t[len + appendLen];

	if (existingData) {
		memcpy(newData, existingData, len);
		delete[] existingData;
	}

	memcpy(newData + len, appendData, appendLen);

	delete[] appendData;

	len += appendLen;
	return newData;
}

#define NUM_AUTO_UPDATE_FILES 2
const char* g_autoUpdateFiles[NUM_AUTO_UPDATE_FILES] = {
	"sprites/hlcoop/hud.txt",
	"commandmenu_sk.txt",
};

const char* UTIL_HashClientDataFiles(bool& overrideDetected) {
	// compute the hash result for client files which should be reacquired from the server if changed.
	// The client must duplicate this hashing logic.
	int len = 0;
	uint8_t* totalFileData = NULL;

	for (int i = 0; i < NUM_AUTO_UPDATE_FILES; i++) {
		totalFileData = UTIL_AppendFileData(g_autoUpdateFiles[i], totalFileData, len, overrideDetected);
	}
	
	uint8_t digest[16];
	memset(digest, 0, sizeof(digest));

	if (totalFileData) {
		MD5Context mdc;
		MD5Init(&mdc);
		MD5Update(&mdc, totalFileData, len);
		MD5Final(digest, &mdc);
	}

	return UTIL_VarArgs("%08X", *(uint32_t*)digest);
}

void UTIL_DeleteClientDataFiles() {
#ifndef CLIENT_DLL
	return; // don't delete the update files!
#else

	static char downloadsDir[256];
	const char* gamedir = gEngfuncs.pfnGetGameDirectory();
	strcpy_safe(downloadsDir, UTIL_VarArgs("%s_downloads/", gamedir), 256);

	for (int i = 0; i < NUM_AUTO_UPDATE_FILES; i++) {
		const char* path = UTIL_VarArgs("%s%s", downloadsDir, g_autoUpdateFiles[i]);
		
		PRINTF("Deleting file: %s\n", path);

		if (!fileExists(path)) {
			continue;
		}

		remove(path);
	}
#endif
}

// https://stackoverflow.com/questions/1628386/normalise-orientation-between-0-and-360
float normalizeRangef(const float value, const float start, const float end)
{
	const float width = end - start;
	const float offsetValue = value - start;   // value relative to 0

	return (offsetValue - (floorf(offsetValue / width) * width)) + start;
	// + start to reset back to start of original range
}

std::vector<std::string> splitString(std::string str, const char* delimiters)
{
	std::vector<std::string> split;

	const char* c_str = str.c_str();
	size_t str_len = strlen(c_str);

	size_t start = strspn(c_str, delimiters);

	while (start < str_len)
	{
		size_t end = strcspn(c_str + start, delimiters);
		split.push_back(str.substr(start, end));
		start += end + strspn(c_str + start + end, delimiters);
	}

	return split;
}

std::string toLowerCase(std::string str) {
	std::string out = str;

	for (int i = 0; str[i]; i++) {
		out[i] = tolower(str[i]);
	}

	return out;
}

std::string toUpperCase(std::string str) {
	std::string out = str;

	for (int i = 0; str[i]; i++) {
		out[i] = toupper(str[i]);
	}

	return out;
}

std::string trimSpaces(std::string s) {
	size_t start = s.find_first_not_of(" \t\n\r");
	size_t end = s.find_last_not_of(" \t\n\r");
	return (start == std::string::npos) ? "" : s.substr(start, end - start + 1);
}

std::string replaceString(std::string subject, std::string search, std::string replace) {
	size_t pos = 0;
	while ((pos = subject.find(search, pos)) != std::string::npos)
	{
		subject.replace(pos, search.length(), replace);
		pos += replace.length();
	}
	return subject;
}

std::string UTIL_UrlEncode(const std::string& decoded)
{
#ifdef ENABLE_CURL
	const auto encoded_value = curl_easy_escape(nullptr, decoded.c_str(), static_cast<int>(decoded.length()));
	std::string result(encoded_value);
	curl_free(encoded_value);
	return result;
#else
	PRINTERR("UTIL_UrlEncode requires the BUILD_CURL flag in CMake\n");
	return "";
#endif
}

bool dirExists(const std::string& path)
{
	struct stat info;

	if (stat(path.c_str(), &info) != 0)
		return false;
	else if (info.st_mode & S_IFDIR)
		return true;
	return false;
}

bool createDir(const std::string& path) {
	if (dirExists(path))
		return true;

	int nError = 0;
#if defined(_WIN32)
	nError = _mkdir(path.c_str());
#else 
	nError = mkdir(path.c_str(), 0733);
#endif
	if (nError != 0) {
		printf("Failed to create directory (error %d)\n", nError);
	}
	return nError == 0;
}

bool isAbsolutePath(const std::string& path) {
	if (path.length() > 1 && path[1] == ':') {
		return true;
	}
	if (path.length() > 1 && (path[0] == '\\' || path[0] == '/' || path[0] == '~')) {
		return true;
	}
	return false;
}

std::string getAbsolutePath(const std::string& relpath) {
	if (isAbsolutePath(relpath)) {
		return relpath;
	}

	char buffer[256];
	if (GetCurrentDir(buffer, sizeof(buffer)) != NULL) {
		std::string abspath = std::string(buffer) + "/" + relpath;

#if defined(WIN32)	
		replace(abspath.begin(), abspath.end(), '/', '\\'); // convert to windows slashes
#endif

		return abspath;
	}
	else {
		return "Error: Unable to get current working directory";
	}

	return relpath;
}

size_t curlWriteString(void* ptr, size_t size, size_t nmemb, void* data) {
	if (!ptr || !data) {
		return 0;
	}
	((std::string*)data)->append((char*)ptr, size * nmemb);
	return size * nmemb;
}

size_t curlWriteFile(void* ptr, size_t size, size_t nmemb, void* stream) {
	return fwrite(ptr, size, nmemb, (FILE*)stream);
}

#ifdef WIN32
#define USER_AGENT_SYSTEM "(Windows)"
#else
#define USER_AGENT_SYSTEM "(Linux)"
#endif

#ifdef CLIENT_DLL
#define USER_AGENT_APP "SevenKewp Client"
#else
#define USER_AGENT_APP "SevenKewp Server"
#endif

int UTIL_CurlRequest_internal(std::string url, void* writeData, bool isString,
	const std::string& postData=g_emptyCurlPostData, const std::vector<std::string>& headers=g_emptyCurlHeaders) {
#ifdef ENABLE_CURL
	// curl_easy_init would do this by itself, but plugins make their first requests on several threads at once
	static std::once_flag curlInit;
	std::call_once(curlInit, []() { curl_global_init(CURL_GLOBAL_DEFAULT); });

	auto curl = curl_easy_init();

	if (curl) {
		curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
		curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 1L);
		curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L); // signals aren't safe with multiple threads
		curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 50L);
		curl_easy_setopt(curl, CURLOPT_TCP_KEEPALIVE, 1L);

		// or a server that never answers would block the thread forever, such as the web server's
		curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
		if (isString) {
			curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L); // not for downloads, which can take longer
		}

		std::string verString = UTIL_SevenKewpClientString(SEVENKEWP_VERSION);
		std::string agent = UTIL_VarArgs("%s %s %s", USER_AGENT_APP, verString.c_str(), USER_AGENT_SYSTEM);

		curl_easy_setopt(curl, CURLOPT_USERAGENT, agent.c_str());
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, isString ? curlWriteString : curlWriteFile);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, writeData);
		curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L); // follow redirects

		if (headers.size()) {
			struct curl_slist* curlHeaders = NULL;
			for (std::string header : headers) {
				curlHeaders = curl_slist_append(curlHeaders, header.c_str());
			}
			curl_easy_setopt(curl, CURLOPT_HTTPHEADER, curlHeaders);
		}

		if (postData.size()) {
			curl_easy_setopt(curl, CURLOPT_POSTFIELDS, postData.c_str());
		}

		// disables HTTPS verifications. No certs needed. Big security hole.
		//curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
		//curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

		CURLcode res = curl_easy_perform(curl);

		if (res != CURLE_OK && isString) {
			*((std::string*)writeData) = std::string("CURL Error: ") + curl_easy_strerror(res);
		}

		long response_code;
		double elapsed;
		curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
		curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME, &elapsed);

		curl_easy_cleanup(curl);
		curl = NULL;

		return response_code;
	}
#else
	PRINTERR("UTIL_Curl* requires the BUILD_CURL flag in CMake\n");
#endif
	return 0;
}

int UTIL_CurlRequest(std::string url, std::string& response_string, const std::string& postData, const std::vector<std::string>& headers) {
	response_string = "";
	return UTIL_CurlRequest_internal(url, &response_string, true, postData, headers);
}

int UTIL_CurlDownload(std::string url, std::string fpath) {
	FILE* fp = fopen(fpath.c_str(), "wb");
	
	if (!fp)
		return -1;

	int ret = UTIL_CurlRequest_internal(url, fp, false);

	fclose(fp);

	return ret;
}

void* GetFunctionAddress(void* libHandle, const char* funcName) {
	return (void*)GetProcAddress((HMODULE)libHandle, funcName);
}

const char* UTIL_SevenKewpClientString(int version, bool includeModName) {
	int patch = version % 10000;			// minor bugfix / optional update
	int minor = (version / 10000) % 10000;	// required update
	int major = version / (10000*10000);	// 0 = pre-release, 1 = post-release
	return UTIL_VarArgs("%s%d.%d.%d", includeModName ? "SevenKewp " : "", major, minor, patch);
}

bool UTIL_AreSevenKewpVersionsCompatible(int clientVersion, int serverVersion) {
	return (clientVersion / 10000) == (serverVersion / 10000) && clientVersion > 0 && serverVersion > 0;
}

uint64_t getEpochMillis() {
	return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

double TimeDifference(uint64_t start, uint64_t end) {
	if (end > start) {
		return (end - start) / 1000.0;
	}
	else {
		return -((start - end) / 1000.0);
	}
}

uint64_t getFileModifiedTime(const char* path) {
	struct stat result;
	if (stat(path, &result) == 0) {
		return result.st_mtime;
	}

	return 0;
}

std::string normalize_path(std::string s)
{
	if (s.size() == 0)
		return s;

	replace(s.begin(), s.end(), '\\', '/');

	std::vector<std::string> parts = splitString(s, "/");
	int depth = 0;
	for (int i = 0; i < (int)parts.size(); i++)
	{
		depth++;
		if (parts[i] == "..")
		{
			depth--;
			if (depth == 0)
			{
				// can only .. up to game root folder, and not any further
				parts.erase(parts.begin() + i);
				i--;
			}
			else if (i > 0)
			{
				parts.erase(parts.begin() + i);
				parts.erase(parts.begin() + (i - 1));
				i -= 2;
			}
		}
	}
	s = "";
	for (int i = 0; i < (int)parts.size(); i++)
	{
		if (i > 0) {
			s += '/';
		}
		s += parts[i];
	}

	return s;
}

std::string getGameFilePath(const char* path, bool matchCase) {
#ifdef CLIENT_DLL
	const char* gameDir = gEngfuncs.pfnGetGameDirectory();
#else
	static char gameDir[MAX_PATH];
	GET_GAME_DIR(gameDir);
#endif

	std::string searchPaths[3] = {
		gameDir + std::string("_addon/"),
		gameDir + std::string("/"),
		gameDir + std::string("_downloads/"),
	};

	std::string lowerPath = toLowerCase(path);

	for (int i = 0; i < 3; i++) {
		std::string searchLower = normalize_path(searchPaths[i] + lowerPath);

		if (fileExists(searchLower.c_str())) {
			return searchLower;
		}

		if (matchCase) {
			std::string searchUpper = normalize_path(searchPaths[i] + path);

			if (fileExists(searchUpper.c_str())) {
				return searchUpper;
			}
		}
	}

	return "";
}

uint8_t* UTIL_LoadFile(const char* fpath, int* outSz) {
	std::string gpath = getGameFilePath(fpath);

	if (gpath.empty()) {
		if (outSz)
			*outSz = 0;

		return NULL;
	}

	return UTIL_LoadFileRoot(gpath.c_str(), outSz);
}


uint8_t* UTIL_LoadFileRoot(const char* fpath, int* outSz) {
	if (outSz)
		*outSz = 0;

	if (!fpath)
		return NULL;

	FILE* f = fopen(fpath, "rb");
	if (!f) {
		return NULL;
	}

	fseek(f, 0, SEEK_END);
	int sz = ftell(f);
	fseek(f, 0, SEEK_SET);

	if (sz < 0) {
		fclose(f);
		return NULL;
	}

	uint8_t* buffer = new uint8_t[sz];

	if ((int)fread(buffer, 1, sz, f) != sz) {
		delete[] buffer;
		fclose(f);
		return NULL;
	}

	fclose(f);

	if (outSz)
		*outSz = sz;

	return buffer;
}

custom_muzzle_flash_t loadCustomMuzzleFlash(const char* path) {
	custom_muzzle_flash_t* cache = g_customMuzzleFlashes.get(path);
	if (cache) {
		return *cache;
	}

	custom_muzzle_flash_t flash;
	memset(&flash, 0, sizeof(custom_muzzle_flash_t));

	std::string fpath = getGameFilePath((std::string("events/") + path).c_str());
	std::ifstream infile(fpath);

	if (fpath.empty() || !infile.is_open()) {
#ifdef CLIENT_DLL
		PRINTF("Failed to load custom muzzle flash file: %s\n", path);
#else
		ALERT(at_console, "Failed to load custom muzzle flash file: %s\n", path);
#endif

		g_customMuzzleFlashes.put(path, flash); // don't lag the client on every shot
		return flash;
	}

	std::string line;
	while (std::getline(infile, line))
	{
		std::string paths[2];

		int comments = line.find("//");
		if (comments != -1) {
			line = line.substr(0, comments);
		}

		line = trimSpaces(line);
		if (line.empty()) {
			continue;
		}

		std::vector<std::string> parts = splitString(line, " \t");

		if (parts.empty()) {
			continue;
		}

		std::string name = trimSpaces(toLowerCase(parts[0]));
		std::string value = parts.size() > 1 ? trimSpaces(parts[1]) : "";

		if (name == "attachment") {
			flash.attachment = atoi(value.c_str());
		}
		else if (name == "bone") {
			flash.bone = atoi(value.c_str());
		}
		else if (name == "spritename") {
			strcpy_safe(flash.sprite, value.c_str(), 64);

#ifdef CLIENT_DLL
			gEngfuncs.CL_LoadModel(flash.sprite, &flash.modelIdx);
#endif
		}
		else if (name == "scale") {
			flash.scale = atoi(value.c_str());
		}
		else if (name == "rendermode") {
			flash.rendermode = atoi(value.c_str());
		}
		else if (name == "colorr") {
			flash.r = atoi(value.c_str());
		}
		else if (name == "colorg") {
			flash.g = atoi(value.c_str());
		}
		else if (name == "colorb") {
			flash.b = atoi(value.c_str());
		}
		else if (name == "transparency") {
			flash.a = atoi(value.c_str());
		}
		else if (name == "offset" && parts.size() >= 4) {
			flash.x = atof(parts[1].c_str());
			flash.y = atof(parts[2].c_str());
			flash.z = atof(parts[3].c_str());
		}
	}

#ifdef CLIENT_DLL
	PRINTF("Loaded custom muzzle flash: %s\n", path);
#endif

	g_customMuzzleFlashes.put(path, flash);

	return flash;
}

void UnloadCustomMuzzleFlashes() {
	g_customMuzzleFlashes.clear();
}

int UTIL_PointContents(const Vector& vec)
{
#ifdef CLIENT_DLL
	int real_contents;
	return gEngfuncs.PM_PointContents((float*)&vec, &real_contents);
#else
	return POINT_CONTENTS(vec);
#endif
}

bool UTIL_PointInLiquid(const Vector& vec)
{
	int contents = UTIL_PointContents(vec);

	switch (contents) {
	case CONTENTS_WATER:
	case CONTENTS_SLIME:
	case CONTENTS_LAVA:
		return true;
	}

	return false;
}

bool UTIL_PointInSplashable(const Vector& vec)
{
	int contents = UTIL_PointContents(vec);

	switch (contents) {
	case CONTENTS_WATER:
	case CONTENTS_SLIME:
		return true;
	}

	return false;
}

bool UTIL_IsLiquidContents(int contents) {
	switch (contents) {
	case CONTENTS_WATER:
	case CONTENTS_SLIME:
	case CONTENTS_LAVA:
		return true;
	}

	return false;
}

bool UTIL_WaterTrace(Vector from, Vector to, Vector& isect) {
	bool fromInLiquid = UTIL_PointInSplashable(from);
	bool toInLiquid = UTIL_PointInSplashable(to);

	// always point into the water
	if (fromInLiquid) {
		Vector temp = from;
		from = to;
		to = temp;
	}

	Vector dir = (to - from).Normalize();
	float len = (to - from).Length();

	if (fromInLiquid == toInLiquid) {
		// try the mid point, in case it's a badly compiled map with a gap at the bottom of the water
		len *= 0.5f;
		to = from + dir * len;
		toInLiquid = UTIL_PointInSplashable(to);
		if (fromInLiquid == toInLiquid) {
			return false;
		}
	}

	Vector test;
	float step = len / 2.0f;
	float t = step;

	while (step > 1) {
		test = from + dir * t;
		step /= 2.0f;

		if (UTIL_PointInSplashable(test)) {
			t -= step;
		}
		else {
			t += step;
		}
	}

	isect = test;

	return true;
}

float clampf(float val, float min, float max) {
	if (val < min) {
		return min;
	}
	if (val > max) {
		return max;
	}
	return val;
}

int clampi(int val, int min, int max) {
	if (val < min) {
		return min;
	}
	if (val > max) {
		return max;
	}
	return val;
}

char* UTIL_VarArgs(const char* format, ...)
{
	va_list		argptr;

#ifdef CLIENT_DLL
	static char		string[1024];
#else
	// Each thread has its own buffer, because the caller reads the result after this returns. When it was
	// shared, a plugin's thread could change the text while the main thread was using it. The engine
	// measures a cvar's new value before copying it, so that overflowed its heap.
	static thread_local char	string[1024];
#endif

	va_start(argptr, format);
	vsnprintf(string, 1024, format, argptr);
	va_end(argptr);

	return string;
}

EXPORT void UTIL_WaterSplashParams(float scale, int playSound, float& ratio, float& sz, float& fps, float& vol, int& pitch, const char*& sample) {
	sz = scale * 34;
	ratio = sz * 0.1f;
	fps = 20 - ratio * 2;

	sample = RANDOM_SOUND_ARRAY(g_waterSplashSounds);
	pitch = 100;
	vol = ratio / 3.0f;

	if (scale < 0.4f && playSound != 2) {
		sample = g_stepSoundsSlosh[RANDOM_LONG(0, 1)];
		vol = 1.0f;
		// no pitch shift to prevent error spam on client
	}
	else {
		if (scale < 0.4f) {
			pitch += 15;
			if (playSound != 3) vol *= 0.7f;
		}
		else if (scale < 0.5f) {
			pitch += 10;
			if (playSound != 3) vol *= 0.8f;
		}
		pitch += RANDOM_LONG(-10, 10);
	}

	if (!playSound)
		vol = 0;
}

void te_debug_box(Vector mins, Vector maxs, float life, RGBA c, int msgType, edict_t* dest) {
	Vector corners[8];

	// Generate all 8 corners of the box
	corners[0] = Vector(mins.x, mins.y, mins.z);
	corners[1] = Vector(maxs.x, mins.y, mins.z);
	corners[2] = Vector(maxs.x, maxs.y, mins.z);
	corners[3] = Vector(mins.x, maxs.y, mins.z);
	corners[4] = Vector(mins.x, mins.y, maxs.z);
	corners[5] = Vector(maxs.x, mins.y, maxs.z);
	corners[6] = Vector(maxs.x, maxs.y, maxs.z);
	corners[7] = Vector(mins.x, maxs.y, maxs.z);

	// Bottom edges
	te_debug_beam(corners[0], corners[1], life, c, msgType, dest);
	te_debug_beam(corners[1], corners[2], life, c, msgType, dest);
	te_debug_beam(corners[2], corners[3], life, c, msgType, dest);
	te_debug_beam(corners[3], corners[0], life, c, msgType, dest);

	// Top edges
	te_debug_beam(corners[4], corners[5], life, c, msgType, dest);
	te_debug_beam(corners[5], corners[6], life, c, msgType, dest);
	te_debug_beam(corners[6], corners[7], life, c, msgType, dest);
	te_debug_beam(corners[7], corners[4], life, c, msgType, dest);

	// Vertical edges
	te_debug_beam(corners[0], corners[4], life, c, msgType, dest);
	te_debug_beam(corners[1], corners[5], life, c, msgType, dest);
	te_debug_beam(corners[2], corners[6], life, c, msgType, dest);
	te_debug_beam(corners[3], corners[7], life, c, msgType, dest);
}

void te_debug_beam(Vector start, Vector end, float life, RGBA c, int msgType, edict_t* dest)
{
#ifdef CLIENT_DLL
	int m_iBeam = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/laserbeam.spr");
	gEngfuncs.pEfxAPI->R_BeamPoints(start, end, m_iBeam, life * 0.1f, 1, 0, 1, 0, 0, 0,
		c.r / 255.0f, c.g / 255.0f, c.b / 255.0f);
#else
	UTIL_BeamPoints(start, end, MODEL_INDEX("sprites/laserbeam.spr"), 0, 0, life, 16, 0,
		c, 0, msgType, NULL, dest);
#endif
}

void UTIL_WaterSplashTrace(Vector from, Vector to, float scale, int playSound, edict_t* skipEnt) {
	Vector surfacePoint;

	if (!UTIL_WaterTrace(from, to, surfacePoint)) {
		return;
	}

#ifdef CLIENT_DLL
	float fps, vol, ratio, sz;
	int pitch;
	const char* sample;
	UTIL_WaterSplashParams(scale, playSound, ratio, sz, fps, vol, pitch, sample);
	sample = RemapFile(sample);

	int splashSprIdx = gEngfuncs.pEventAPI->EV_FindModelIndex(RemapFile("sprites/splash2.spr"));
	int wakeSprIdx = gEngfuncs.pEventAPI->EV_FindModelIndex(RemapFile("sprites/splashwake.spr"));

	EF_WaterSplash(surfacePoint, splashSprIdx, wakeSprIdx, sample, scale, fps, vol, pitch);
#else
	UTIL_WaterSplashMsg(surfacePoint + Vector(0, 0, 1), scale, playSound, skipEnt);
#endif
}

bool UTIL_ParseHexColor(const char* hex, int& r, int& g, int& b) {
	if (!hex || strlen(hex) < 3)
		return false;

	static const unsigned char hex_lut[256] = {
		// 0x00 – 0x0F
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		// 0x10 – 0x1F
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		// 0x20 – 0x2F
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		// 0x30 – 0x3F   ('0'–'9')
		0,1,2,3,4,5,6,7,8,9, 0,0,0,0,0,0,
		// 0x40 – 0x4F   ('A'–'O')
		0,10,11,12,13,14,15,0,0,0,0,0,0,0,0,0,
		// 0x50 – 0x5F   ('P'–'_')
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		// 0x60 – 0x6F   ('`'–'o')
		0,10,11,12,13,14,15,0,0,0,0,0,0,0,0,0,
		// 0x70 – 0x7F   ('p'–DEL)
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		// 0x80 – 0xFF
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
		0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
	};

	r = hex_lut[(uint8_t)hex[0]] * 17;
	g = hex_lut[(uint8_t)hex[1]] * 17;
	b = hex_lut[(uint8_t)hex[2]] * 17;

	return true;
}

// compress to a 16 bit "float" that can display all uint values
// with suffixes to hide precision (2k instead of 2321)
uint16_t UTIL_CompressUint(uint32_t v) {
	uint16_t mantissa = 0;
	uint16_t exponent = 0;
	
	if (v >= 1000*1000*10) {
		mantissa = v / (1000U*1000U);
		exponent = 2;
	}
	else if (v >= 1000 * 10) {
		mantissa = v / 1000U;
		exponent = 1;
	}
	else {
		mantissa = v;
		exponent = 0;
	}

	return (exponent << 14) | mantissa;
}

uint32_t UTIL_DecompressUint(uint16_t v) {
	uint32_t mantissa = v & 0x3FFF;
	uint32_t exponent = (v >> 14);

	switch (exponent) {
	case 0: return mantissa;
	case 1: return mantissa * 1000U;
	case 2: return mantissa * 1000U * 1000U;
	default: return mantissa * 1000U * 1000U * 1000U; // not possible but here anyway
	}
}

EXPORT float UTIL_Lerp(float start, float end, float t) {
	return start + (end - start) * clampf(t, 0, 1);
}

Vector UTIL_ConeFromDegrees(float degrees) {
	float s = sinf((degrees * 0.5f) * (float)M_PI / 180.0f);
	return Vector(s, s, s);
}

Vector UTIL_ConeFromDegrees(float degreesX, float degreesY) {
	float sx = sinf((degreesX * 0.5f) * (float)M_PI / 180.0f);
	float sy = sinf((degreesY * 0.5f) * (float)M_PI / 180.0f);
	return Vector(sx, sy, 0);
}

FILE* UTIL_OpenFile(const char* path, const char* mode) {
	static char gpath[MAX_PATH];
	gpath[0] = 0;

#ifdef CLIENT_DLL
	strcat_safe(gpath, gEngfuncs.pfnGetGameDirectory(), MAX_PATH);
#else
	GET_GAME_DIR(gpath);
#endif
	strcat_safe(gpath, path, MAX_PATH);
	FILE* f = fopen(gpath, mode);

	if (!f) {
#ifdef CLIENT_DLL
		PRINTF("Failed to open '%s' in mode '%s' (code %d)\n", gpath, mode, errno);
#else
		ALERT(at_error, "Failed to open '%s' in mode '%s' (code %d)\n", gpath, mode, errno);
#endif
	}

	return f;
}

int BitIndex(uint32_t mask) {
	if (mask == 0) return -1; // or handle error

#if defined(_MSC_VER)
	unsigned long index;
	_BitScanForward(&index, mask);
	return (int)index;
#else
	return __builtin_ctz(mask);
#endif
}

float GetSequenceDuration(studiohdr_t* pstudiohdr, int iseq) {
	iseq = V_clamp(iseq, 0, pstudiohdr->numseq);
	mstudioseqdesc_t* pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + iseq;
	return (pseqdesc->numframes - 1) / pseqdesc->fps;
}

bool UTIL_ModelIsSprite(int modelidx) {
#ifdef CLIENT_DLL
	model_s* mdl = gEngfuncs.hudGetModelByIndex(modelidx);
	return mdl && mdl->type == mod_sprite;
#else
	return g_spriteIndexes[modelidx] != 0;
#endif
}

int UTIL_GetRenderFxOpacity(int renderfx, int renderamt, float t) {
	// RE from CL_FxBlend
	int blend = renderamt;

	switch (renderfx) {
	case kRenderFxPulseSlow:
		blend += sinf(t * 2.0f) * 16.0f;
		break;
	case kRenderFxPulseFast:
		blend += sinf(t * 8.0f) * 16.0f;
		break;
	case kRenderFxPulseSlowWide:
		blend += sinf(t * 2.0f) * 64.0f;
		break;
	case kRenderFxPulseFastWide:
		blend += sinf(t * 8.0f) * 64.0f;
		break;
	case kRenderFxFadeSlow:
		if (--renderamt < 0)
			renderamt = 0;
		blend = renderamt;
		break;
	case kRenderFxFadeFast:
		renderamt -= 4;
		if (renderamt < 0)
			renderamt = 0;
		blend = renderamt;
		break;
	case kRenderFxSolidSlow:
		if (++renderamt > 255)
			renderamt = 255;
		blend = renderamt;
		break;
	case kRenderFxSolidFast:
		renderamt += 4;
		if (renderamt > 255)
			renderamt = 255;
		blend = renderamt;
		break;
	case kRenderFxStrobeSlow:
		if (sinf(t * 4.0f) * 20.0f < 0)
			return 0;
		break;
	case kRenderFxStrobeFast:
		if (sinf(t * 16.0f) * 20.0f < 0)
			return 0;
		break;
	case kRenderFxStrobeFaster:
		if (sinf(t * 36.0f) * 20.0f < 0)
			return 0;
		break;
	case kRenderFxFlickerSlow: {
		float s = sinf(t * 2.0f) + sinf(t * 17.0f);
		if (s * 20.0f < 0)
			return 0;
		break;
	}
	case kRenderFxFlickerFast: {
		float s = sinf(t * 16.0f) + sinf(t * 23.0f);
		if (s * 20.0f < 0)
			return 0;
		break;
	}
	case kRenderFxHologram:
	case kRenderFxDistort: {
		//float dist = DotProduct(ent->origin - r_origin, vpn);
		float dist = 1; // TODO: this only works for the view model

		if (renderfx == kRenderFxHologram)
			renderamt = 180;

		if (dist <= 0)
			return 0;

		if (dist <= 100)
			blend = 180;
		else
			blend = (1.0f - (dist - 100.0f) / 400.0f) * 180.0f;

#ifdef CLIENT_DLL
		blend += gEngfuncs.pfnRandomLong(-32, 31);
#else
		blend += RANDOM_LONG(-32, 31);
#endif
		break;
	}
	default:
		break;
	}

	return clampi(blend, 0, 255);
}

#ifndef CLIENT_DLL
float UTIL_WeaponTimeBase(void)
{
#if defined( CLIENT_WEAPONS )
	return 0.0;
#else
	return gpGlobals->time;
#endif
}
#endif