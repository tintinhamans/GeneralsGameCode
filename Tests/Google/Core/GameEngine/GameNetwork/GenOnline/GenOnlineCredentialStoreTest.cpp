#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/CredentialStore.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <fstream>
#include <iterator>
#include <string>

namespace
{
std::string& TestPath()
{
	static std::string path;
	return path;
}

std::string ProvideTestPath()
{
	return TestPath();
}

// A credentials file in the temp folder, made read-only on demand so the store's write fails
class CredentialStoreTest : public ::testing::Test
{
protected:
	void SetUp() override
	{
		char folder[MAX_PATH] = {};
		GetTempPathA(MAX_PATH, folder);
		TestPath() = std::string(folder) + "genonline_credential_store_test_" + std::to_string(GetCurrentProcessId()) + ".json";
		Remove();
		ServiceConnection::ConfigureCredentialStore(&ProvideTestPath);
	}

	void TearDown() override
	{
		Remove();
		ServiceConnection::ConfigureCredentialStore(nullptr);
	}

	static void SetReadOnly(bool readOnly)
	{
		SetFileAttributesA(TestPath().c_str(), readOnly ? FILE_ATTRIBUTE_READONLY : FILE_ATTRIBUTE_NORMAL);
	}

	static std::string FileBytes()
	{
		std::ifstream file(TestPath(), std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
	}

	static void Remove()
	{
		SetReadOnly(false);
		DeleteFileA(TestPath().c_str());
		DeleteFileA((TestPath() + ".tmp").c_str());
	}
};
}

TEST_F(CredentialStoreTest, ADeleteThatCannotBeWrittenStillHidesTheSavedToken)
{
	ASSERT_TRUE(ServiceConnection::SaveRefreshToken("live", "revoked-token"));
	SetReadOnly(true);

	EXPECT_FALSE(ServiceConnection::DeleteRefreshToken("live"));

	std::string token;
	EXPECT_FALSE(ServiceConnection::LoadRefreshToken("live", token));
}

TEST_F(CredentialStoreTest, ASaveAfterAnUnwrittenDeleteIsFoundAgain)
{
	ASSERT_TRUE(ServiceConnection::SaveRefreshToken("live", "revoked-token"));
	SetReadOnly(true);
	EXPECT_FALSE(ServiceConnection::DeleteRefreshToken("live"));

	EXPECT_FALSE(ServiceConnection::SaveRefreshToken("live", "new-token"));
	std::string token;
	ASSERT_TRUE(ServiceConnection::LoadRefreshToken("live", token));
	EXPECT_EQ(token, "new-token");
}

TEST_F(CredentialStoreTest, TheDeleteIsWrittenOnceTheFileCanBeWrittenAgain)
{
	ASSERT_TRUE(ServiceConnection::SaveRefreshToken("live", "revoked-token"));
	ASSERT_TRUE(ServiceConnection::SaveRefreshToken("test", "other-token"));
	SetReadOnly(true);
	EXPECT_FALSE(ServiceConnection::DeleteRefreshToken("live"));

	SetReadOnly(false);
	ASSERT_TRUE(ServiceConnection::SaveRefreshToken("test", "other-token-2"));

	// the write empties the in-memory overlay, so these reads come from the file alone
	std::string token;
	EXPECT_FALSE(ServiceConnection::LoadRefreshToken("live", token));
	ASSERT_TRUE(ServiceConnection::LoadRefreshToken("test", token));
	EXPECT_EQ(token, "other-token-2");
}

TEST_F(CredentialStoreTest, ARetriedDeleteIsWrittenOnceTheFileCanBeWrittenAgain)
{
	ASSERT_TRUE(ServiceConnection::SaveRefreshToken("live", "revoked-token"));
	const std::string before = FileBytes();
	SetReadOnly(true);
	EXPECT_FALSE(ServiceConnection::DeleteRefreshToken("live"));

	SetReadOnly(false);
	EXPECT_TRUE(ServiceConnection::DeleteRefreshToken("live"));

	EXPECT_NE(FileBytes(), before);
}
#endif
