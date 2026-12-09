#include "tags.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool cond, const char* expr, int line)
{
    if (!cond) {
        std::cerr << "FAIL [test_tags.cpp:" << line << "]: " << expr << '\n';
        ++g_failures;
    }
}

#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

struct TempFile {
    std::filesystem::path path;

    explicit TempFile(const std::string& name)
        : path(std::filesystem::temp_directory_path() / name)
    {}

    ~TempFile()
    {
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }

    bool write_bytes(const std::vector<uint8_t>& bytes) const
    {
        FILE* f = std::fopen(path.string().c_str(), "wb");
        if (!f) return false;
        const size_t n = bytes.empty() ? 0 : std::fwrite(bytes.data(), 1, bytes.size(), f);
        std::fclose(f);
        return n == bytes.size();
    }

    FILE* open_read() const
    {
        return std::fopen(path.string().c_str(), "rb");
    }
};

void append_be32(std::vector<uint8_t>& out, uint32_t v)
{
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(v & 0xFF));
}

void append_le32(std::vector<uint8_t>& out, uint32_t v)
{
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

void append_syncsafe(std::vector<uint8_t>& out, uint32_t v)
{
    out.push_back(static_cast<uint8_t>((v >> 21) & 0x7F));
    out.push_back(static_cast<uint8_t>((v >> 14) & 0x7F));
    out.push_back(static_cast<uint8_t>((v >> 7) & 0x7F));
    out.push_back(static_cast<uint8_t>(v & 0x7F));
}

void append_id3v23_frame(std::vector<uint8_t>& out, const char id[4], const std::string& text)
{
    out.insert(out.end(), id, id + 4);
    append_be32(out, static_cast<uint32_t>(1 + text.size()));
    out.push_back(0);
    out.push_back(0);
    out.push_back(0x03); // UTF-8
    out.insert(out.end(), text.begin(), text.end());
}

void test_null_and_missing_files()
{
    fm::TrackTags tags{"dirty", "dirty"};
    CHECK(!fm::read_tags(nullptr, tags));
    CHECK(tags.title.empty());
    CHECK(tags.artist.empty());

    const std::filesystem::path missing =
        std::filesystem::temp_directory_path() / "gta6_test_nonexistent_audio_123456.mp3";
    std::error_code ec;
    std::filesystem::remove(missing, ec);
    FILE* f = std::fopen(missing.string().c_str(), "rb");
    CHECK(f == nullptr);
    CHECK(!fm::read_tags(f, tags));
    CHECK(tags.title.empty());
    CHECK(tags.artist.empty());
}

void test_invalid_and_truncated_files()
{
    {
        TempFile tf("gta6_test_empty.mp3");
        CHECK(tf.write_bytes({}));
        FILE* f = tf.open_read();
        CHECK(f != nullptr);
        fm::TrackTags tags;
        CHECK(!fm::read_tags(f, tags));
        std::fclose(f);
    }
    {
        TempFile tf("gta6_test_garbage.bin");
        CHECK(tf.write_bytes({0x01, 0x02, 0x03, 0x04, 0xFF, 0xFB, 0x90, 0x64, 0x00, 0x11, 0x22, 0x33, 0x44}));
        FILE* f = tf.open_read();
        CHECK(f != nullptr);
        fm::TrackTags tags;
        CHECK(!fm::read_tags(f, tags));
        std::fclose(f);
    }
    {
        // Truncated ID3v2 header claiming a huge tag and oversized frame
        TempFile tf("gta6_test_truncated_id3.mp3");
        std::vector<uint8_t> data{'I', 'D', '3', 3, 0, 0};
        append_syncsafe(data, 5000);
        data.insert(data.end(), {'T', 'I', 'T', '2', 0x7F, 0xFF, 0xFF, 0xFF, 0, 0, 0});
        CHECK(tf.write_bytes(data));
        FILE* f = tf.open_read();
        CHECK(f != nullptr);
        fm::TrackTags tags;
        CHECK(!fm::read_tags(f, tags));
        CHECK(tags.title.empty());
        CHECK(tags.artist.empty());
        std::fclose(f);
    }
}

void test_id3v23_and_id3v1()
{
    // Synthetic ID3v2.3 MP3
    {
        TempFile tf("gta6_test_id3v23.mp3");
        std::vector<uint8_t> body;
        append_id3v23_frame(body, "TIT2", "Night Drive");
        append_id3v23_frame(body, "TPE1", "Synthwave Duo");

        std::vector<uint8_t> file{'I', 'D', '3', 3, 0, 0};
        append_syncsafe(file, static_cast<uint32_t>(body.size()));
        file.insert(file.end(), body.begin(), body.end());
        // Dummy MP3 frame bytes
        file.insert(file.end(), {0xFF, 0xFB, 0x90, 0x64, 0x00, 0x00});

        CHECK(tf.write_bytes(file));
        FILE* f = tf.open_read();
        CHECK(f != nullptr);
        fm::TrackTags tags;
        CHECK(fm::read_tags(f, tags));
        std::fclose(f);

        CHECK(tags.title == "Night Drive");
        CHECK(tags.artist == "Synthwave Duo");
        CHECK(fm::format_track(tags, "fallback.mp3") == "Synthwave Duo - Night Drive");
    }

    // Synthetic ID3v1-only MP3 (128 bytes at tail)
    {
        TempFile tf("gta6_test_id3v1.mp3");
        std::vector<uint8_t> file(160, 0);
        file[0] = 0xFF;
        file[1] = 0xFB;
        const size_t tag = file.size() - 128;
        file[tag + 0] = 'T';
        file[tag + 1] = 'A';
        file[tag + 2] = 'G';
        const std::string title = "Vice Sunset";
        const std::string artist = "Leonida";
        for (size_t i = 0; i < title.size(); ++i) file[tag + 3 + i] = static_cast<uint8_t>(title[i]);
        for (size_t i = 0; i < artist.size(); ++i) file[tag + 33 + i] = static_cast<uint8_t>(artist[i]);

        CHECK(tf.write_bytes(file));
        FILE* f = tf.open_read();
        CHECK(f != nullptr);
        fm::TrackTags tags;
        CHECK(fm::read_tags(f, tags));
        std::fclose(f);

        CHECK(tags.title == "Vice Sunset");
        CHECK(tags.artist == "Leonida");
    }
}

void test_flac_and_wav_and_format()
{
    // Synthetic FLAC with VORBIS_COMMENT block (type 4, last = 0x84)
    {
        TempFile tf("gta6_test_flac.flac");
        std::vector<uint8_t> comment;
        const std::string vendor = "test";
        append_le32(comment, static_cast<uint32_t>(vendor.size()));
        comment.insert(comment.end(), vendor.begin(), vendor.end());
        append_le32(comment, 2);
        const std::string c1 = "TITLE=Ocean View";
        append_le32(comment, static_cast<uint32_t>(c1.size()));
        comment.insert(comment.end(), c1.begin(), c1.end());
        const std::string c2 = "ARTIST=KittyTune";
        append_le32(comment, static_cast<uint32_t>(c2.size()));
        comment.insert(comment.end(), c2.begin(), c2.end());

        std::vector<uint8_t> file{'f', 'L', 'a', 'C', 0x84,
                                  static_cast<uint8_t>((comment.size() >> 16) & 0xFF),
                                  static_cast<uint8_t>((comment.size() >> 8) & 0xFF),
                                  static_cast<uint8_t>(comment.size() & 0xFF)};
        file.insert(file.end(), comment.begin(), comment.end());

        CHECK(tf.write_bytes(file));
        FILE* f = tf.open_read();
        CHECK(f != nullptr);
        fm::TrackTags tags;
        CHECK(fm::read_tags(f, tags));
        std::fclose(f);

        CHECK(tags.title == "Ocean View");
        CHECK(tags.artist == "KittyTune");
    }

    // Synthetic WAV with LIST/INFO
    {
        TempFile tf("gta6_test_wav.wav");
        std::vector<uint8_t> list{'I', 'N', 'F', 'O'};
        const std::string title = "Radio Intro";
        list.insert(list.end(), {'I', 'N', 'A', 'M'});
        append_le32(list, static_cast<uint32_t>(title.size() + 1));
        list.insert(list.end(), title.begin(), title.end());
        list.push_back(0);
        // Word-align if odd length (title.size() + 1 == 12, even)

        std::vector<uint8_t> file{'R', 'I', 'F', 'F'};
        append_le32(file, static_cast<uint32_t>(4 + 8 + list.size()));
        file.insert(file.end(), {'W', 'A', 'V', 'E', 'L', 'I', 'S', 'T'});
        append_le32(file, static_cast<uint32_t>(list.size()));
        file.insert(file.end(), list.begin(), list.end());

        CHECK(tf.write_bytes(file));
        FILE* f = tf.open_read();
        CHECK(f != nullptr);
        fm::TrackTags tags;
        CHECK(fm::read_tags(f, tags));
        std::fclose(f);

        CHECK(tags.title == "Radio Intro");
        CHECK(tags.artist.empty());
        CHECK(fm::format_track(tags, "fallback.wav") == "Radio Intro");
    }

    CHECK(fm::format_track(fm::TrackTags{}, "track.mp3") == "track.mp3");
}

} // namespace

int main()
{
    test_null_and_missing_files();
    test_invalid_and_truncated_files();
    test_id3v23_and_id3v1();
    test_flac_and_wav_and_format();

    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed in test_tags\n";
        return 1;
    }
    std::cout << "test_tags: all checks passed\n";
    return 0;
}
