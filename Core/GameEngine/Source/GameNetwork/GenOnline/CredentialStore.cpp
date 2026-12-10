#include "GameNetwork/GenOnline/CredentialStore.h"
#include "GameNetwork/GenOnline/json.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#if defined(_WIN32)
#include <wincrypt.h>
#elif defined(__APPLE__)
// MacTypes.h declares its own Byte, which collides with the precompiled BaseTypes.h Byte.
#define Byte MacTypesByte
#include <Security/Security.h>
#undef Byte
#include <filesystem>
#endif
#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <cstdio>
#include <mutex>
#include <vector>

#if defined(_WIN32)
#pragma comment(lib, "Crypt32.lib")
#endif

namespace ServiceConnection
{
namespace
{
using Json = nlohmann::json;

std::mutex storeMutex;
std::string (*pathProvider)() = nullptr;
void (*logSink)(const std::string&) = nullptr;
// entries that could not be written, they win over the file and use the same layout, and a null entry is a delete that
// could not be written so the file's copy stays hidden
Json overlay = Json::object();
bool fileUnreadable = false;

void Log(const std::string& line)
{
	static std::string previous;
	if (previous == line)
		return;
	previous = line;
	if (logSink)
		logSink(line);
}

std::string Describe(const char* operation, unsigned long code)
{
	return std::string("[Connection] Credentials ") + operation + " failed (" + std::to_string(code) + "), kept for this session only";
}

#if defined(__APPLE__)
// The document lives in a generic password item of the login keychain, and the file only names that item.
const char KeychainService[] = "Generals Online";
const std::string KeychainMarker = "GenOnline keychain item ";

CFStringRef CreateCFString(const std::string& text)
{
	return CFStringCreateWithBytes(kCFAllocatorDefault, (const UInt8*)text.data(), (CFIndex)text.size(), kCFStringEncodingUTF8, false);
}

CFMutableDictionaryRef CreateKeychainQuery(const std::string& account)
{
	CFMutableDictionaryRef query = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFStringRef service = CreateCFString(KeychainService);
	CFStringRef accountName = CreateCFString(account);
	CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
	CFDictionarySetValue(query, kSecAttrService, service);
	CFDictionarySetValue(query, kSecAttrAccount, accountName);
	CFRelease(service);
	CFRelease(accountName);
	return query;
}

bool Protect(const std::string& plain, std::string& blob, unsigned long& error)
{
	// one item per credentials file, so the instances of a multi-instance debug build keep their own logins
	const std::string account = pathProvider ? std::filesystem::path(pathProvider()).filename().string() : std::string();
	if (account.empty())
	{
		error = (unsigned long)errSecParam;
		return false;
	}

	CFDataRef data = CFDataCreate(kCFAllocatorDefault, (const UInt8*)plain.data(), (CFIndex)plain.size());
	CFMutableDictionaryRef query = CreateKeychainQuery(account);
	CFMutableDictionaryRef update = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionarySetValue(update, kSecValueData, data);
	OSStatus status = SecItemUpdate(query, update);
	if (status == errSecItemNotFound)
	{
		CFDictionarySetValue(query, kSecValueData, data);
		status = SecItemAdd(query, nullptr);
	}
	CFRelease(update);
	CFRelease(query);
	CFRelease(data);

	if (status != errSecSuccess)
	{
		error = (unsigned long)status;
		return false;
	}
	blob = KeychainMarker + account;
	return true;
}

bool Unprotect(const std::string& blob, std::string& plain, unsigned long& error)
{
	if (blob.size() <= KeychainMarker.size() || blob.compare(0, KeychainMarker.size(), KeychainMarker) != 0)
	{
		error = ERROR_INVALID_DATA;
		return false;
	}

	CFMutableDictionaryRef query = CreateKeychainQuery(blob.substr(KeychainMarker.size()));
	CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
	CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitOne);
	CFTypeRef result = nullptr;
	const OSStatus status = SecItemCopyMatching(query, &result);
	CFRelease(query);

	if (status != errSecSuccess || result == nullptr || CFGetTypeID(result) != CFDataGetTypeID())
	{
		if (result != nullptr)
			CFRelease(result);
		error = status != errSecSuccess ? (unsigned long)status : ERROR_INVALID_DATA;
		return false;
	}
	CFDataRef data = (CFDataRef)result;
	plain.assign((const char*)CFDataGetBytePtr(data), (size_t)CFDataGetLength(data));
	CFRelease(result);
	return true;
}
#elif !defined(_WIN32)
// Linux has no secret store every desktop and Steam game mode provide, so the document stays plain in a file only the user can read.
bool Protect(const std::string& plain, std::string& blob, unsigned long& error)
{
	blob = plain;
	error = 0;
	return true;
}

bool Unprotect(const std::string& blob, std::string& plain, unsigned long& error)
{
	(void)blob;
	(void)plain;
	error = 0;
	return false;
}
#else
bool Protect(const std::string& plain, std::string& blob, unsigned long& error)
{
	DATA_BLOB input{ (DWORD)plain.size(), (BYTE*)plain.data() };
	DATA_BLOB output{};
	if (!CryptProtectData(&input, L"GO Credentials", nullptr, nullptr, nullptr, 0, &output))
	{
		error = GetLastError();
		return false;
	}
	blob.assign((const char*)output.pbData, output.cbData);
	LocalFree(output.pbData);
	return true;
}

bool Unprotect(const std::string& blob, std::string& plain, unsigned long& error)
{
	DATA_BLOB input{ (DWORD)blob.size(), (BYTE*)blob.data() };
	DATA_BLOB output{};
	if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr, 0, &output))
	{
		error = GetLastError();
		return false;
	}
	plain.assign((const char*)output.pbData, output.cbData);
	SecureZeroMemory(output.pbData, output.cbData);
	LocalFree(output.pbData);
	return true;
}
#endif

void Normalize(Json& doc)
{
	if (!doc.is_object())
		doc = Json::object();
	if (!doc.contains("tokens") || !doc["tokens"].is_object())
		doc["tokens"] = Json::object();
	if (!doc.contains("proxies") || !doc["proxies"].is_object())
		doc["proxies"] = Json::object();
}

// the stored document, a file that cannot be read counts as empty and is never overwritten
Json ReadFile()
{
	fileUnreadable = false;
	Json doc = Json::object();
	if (!pathProvider)
		return doc;
	const std::string path = pathProvider();
	std::string bytes;
	if (FILE* file = fopen(path.c_str(), "rb"))
	{
		fseek(file, 0, SEEK_END);
		const long size = ftell(file);
		fseek(file, 0, SEEK_SET);
		if (size > 0)
		{
			bytes.resize(size);
			if (fread(bytes.data(), 1, size, file) != (size_t)size)
				bytes.clear();
		}
		fclose(file);
	}
	if (bytes.empty())
		return doc;
	// a file that was never encrypted still loads
	Json parsed = Json::parse(bytes, nullptr, false);
	if (!parsed.is_discarded() && parsed.is_object())
		return parsed;
	std::string plain;
	unsigned long error = 0;
	if (Unprotect(bytes, plain, error))
	{
		parsed = Json::parse(plain, nullptr, false);
		if (!plain.empty())
			SecureZeroMemory(plain.data(), plain.size());
		if (!parsed.is_discarded() && parsed.is_object())
			return parsed;
		error = ERROR_INVALID_DATA;
	}
	fileUnreadable = true;
	Log(Describe("read", error));
	return doc;
}

Json Merged()
{
	Json doc = ReadFile();
	Normalize(doc);
	Json over = overlay;
	Normalize(over);
	for (const char* section : { "tokens", "proxies" })
	{
		for (auto it = over[section].begin(); it != over[section].end(); ++it)
		{
			if (it.value().is_null())
				doc[section].erase(it.key());
			else
				doc[section][it.key()] = it.value();
		}
	}
	return doc;
}

#if !defined(_WIN32)
FILE* OpenPrivateFile(const std::string& path)
{
	const int descriptor = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR);
	if (descriptor < 0)
	{
		return nullptr;
	}
	fchmod(descriptor, S_IRUSR | S_IWUSR);
	FILE* file = fdopen(descriptor, "wb");
	if (file == nullptr)
	{
		close(descriptor);
	}
	return file;
}
#endif

bool WriteFile(const Json& doc)
{
	if (!pathProvider || fileUnreadable)
		return false;
	std::string plain;
	try
	{
		plain = doc.dump();
	}
	catch (...)
	{
		Log(Describe("write", ERROR_INVALID_DATA));
		return false;
	}
	std::string blob;
	unsigned long error = 0;
	const bool encrypted = Protect(plain, blob, error);
	if (!plain.empty())
		SecureZeroMemory(plain.data(), plain.size());
	if (!encrypted)
	{
		Log(Describe("encrypt", error));
		return false;
	}
	const std::string path = pathProvider();
	if (path.empty())
		return false;
	const std::string temp = path + ".tmp";
	bool saved = false;
#if !defined(_WIN32)
	if (FILE* file = OpenPrivateFile(temp))
#else
	if (FILE* file = fopen(temp.c_str(), "wb"))
#endif
	{
		saved = fwrite(blob.data(), 1, blob.size(), file) == blob.size();
		if (fclose(file) != 0)
			saved = false;
	}
	if (saved)
		saved = MoveFileExA(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
	if (!saved)
	{
		Log(Describe("write", GetLastError()));
		DeleteFileA(temp.c_str());
	}
	return saved;
}

// changes one entry and rewrites the whole file, when that fails the entry stays in the overlay for this session
bool Change(const char* section, const std::string& key, const Json* value)
{
	std::lock_guard<std::mutex> lock(storeMutex);
	Json doc = Merged();
	if (value)
		doc[section][key] = *value;
	else
		doc[section].erase(key);
	if (WriteFile(doc))
	{
		overlay = Json::object();
		return true;
	}
	Normalize(overlay);
	overlay[section][key] = value ? *value : Json(nullptr);
	return false;
}

bool Find(const char* section, const std::string& key, Json& value)
{
	std::lock_guard<std::mutex> lock(storeMutex);
	const Json doc = Merged();
	const auto it = doc[section].find(key);
	if (it == doc[section].end())
		return false;
	value = *it;
	return true;
}

// a delete that could not be written is retried even though the merged view already hides the entry
bool Remove(const char* section, const std::string& key)
{
	Json value;
	bool pending;
	{
		std::lock_guard<std::mutex> lock(storeMutex);
		pending = overlay.is_object() && overlay.contains(section) && overlay[section].is_object() && overlay[section].contains(key)
			&& overlay[section][key].is_null();
	}
	if (!pending && !Find(section, key, value))
		return true;
	return Change(section, key, nullptr);
}
}

void ConfigureCredentialStore(std::string (*provider)())
{
	std::lock_guard<std::mutex> lock(storeMutex);
	pathProvider = provider;
}

void SetCredentialLogSink(void (*sink)(const std::string&))
{
	std::lock_guard<std::mutex> lock(storeMutex);
	logSink = sink;
}

bool SaveProxyLogin(const std::string& proxyKey, const std::string& user, const std::string& password)
{
	if (proxyKey.empty())
		return false;
	const Json value = { { "user", user }, { "password", password } };
	return Change("proxies", proxyKey, &value);
}

bool LoadProxyLogin(const std::string& proxyKey, std::string& user, std::string& password)
{
	Json value;
	if (proxyKey.empty() || !Find("proxies", proxyKey, value) || !value.is_object() || !value.contains("user") || !value["user"].is_string())
		return false;
	user = value["user"].get<std::string>();
	password = value.contains("password") && value["password"].is_string() ? value["password"].get<std::string>() : std::string();
	return !user.empty();
}

bool DeleteProxyLogin(const std::string& proxyKey)
{
	return proxyKey.empty() || Remove("proxies", proxyKey);
}

bool SaveRefreshToken(const std::string& serverKey, const std::string& token)
{
	if (serverKey.empty() || token.empty())
		return false;
	const Json value = token;
	return Change("tokens", serverKey, &value);
}

bool LoadRefreshToken(const std::string& serverKey, std::string& token)
{
	Json value;
	if (serverKey.empty() || !Find("tokens", serverKey, value) || !value.is_string())
		return false;
	token = value.get<std::string>();
	return !token.empty();
}

bool DeleteRefreshToken(const std::string& serverKey)
{
	return serverKey.empty() || Remove("tokens", serverKey);
}
}
