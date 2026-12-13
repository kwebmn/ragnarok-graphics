#include "core/voice_pipe.hpp"

#include <string>
#include <vector>
#include "test.hpp"

using namespace uagfx::voicepipe;

// 3.0.26-beta.16: uaro-voice.exe's lines to the game, one a message - each read back as written
TEST(voice_pipe_lines_read_back) {
    Message m;
    m.kind = Kind::Heard;
    m.language = "uk";
    m.ms = 840;
    m.text = "\xD1\x85\xD1\x82\xD0\xBE \xD0\xB9\xD0\xB4\xD0\xB5 \xD0\xBD\xD0\xB0 \xD0\x91\xD0\xB0\xD1\x84\xD0\xBE"
             "\xD0\xBC\xD0\xB5\xD1\x82\xD0\xB0?";  // «хто йде на Бафомета?»
    Message back;
    CHECK(parse(line(m), back));
    CHECK(back.kind == Kind::Heard);
    CHECK_EQ(back.language, std::string("uk"));
    CHECK_EQ(back.ms, 840);
    CHECK_EQ(back.text, m.text);

    Message f;
    f.kind = Kind::Fail;
    f.problem = "mic";
    f.code = 0x20;
    f.text = "waveInOpen";
    CHECK(parse(line(f), back));
    CHECK(back.kind == Kind::Fail);
    CHECK_EQ(back.problem, std::string("mic"));
    CHECK_EQ(back.code, uint32_t(0x20));
    CHECK_EQ(back.text, std::string("waveInOpen"));

    Message g;
    g.kind = Kind::Got;
    g.done = 123456789012ull;
    g.total = 190970585ull;
    CHECK(parse(line(g), back));
    CHECK(back.kind == Kind::Got);
    CHECK_EQ(back.done, uint64_t(123456789012ull));
    CHECK_EQ(back.total, uint64_t(190970585ull));

    Message r;
    r.kind = Kind::Ready;
    r.threads = 4;
    CHECK(parse(line(r), back));
    CHECK(back.kind == Kind::Ready);
    CHECK_EQ(back.threads, 4);
    for (Kind k : {Kind::Speech, Kind::Done, Kind::Paused, Kind::Silent, Kind::Faded}) {
        Message s;
        s.kind = k;
        CHECK(parse(line(s), back));
        CHECK(back.kind == k);
    }
}

// A line is one line: its words' line breaks become spaces
TEST(voice_pipe_a_message_is_one_line) {
    Message m;
    m.kind = Kind::Log;
    m.text = "one\ntwo\r\nthree";
    const std::string l = line(m);
    CHECK_EQ(l.find('\n'), l.size() - 1);
    Message back;
    CHECK(parse(l, back));
    CHECK_EQ(back.text, std::string("one two  three"));
}

// What is no message of ours is no message
TEST(voice_pipe_takes_no_stranger) {
    Message m;
    CHECK(!parse("", m));
    CHECK(!parse("hello world\n", m));
    CHECK(!parse("heard\n", m));  // its language and time missing
}

// Bytes from the pipe as they come: whole lines out, a broken one kept for the next read
TEST(voice_pipe_splits_its_bytes_into_lines) {
    std::string buffer = "ready 4\nspee";
    std::vector<std::string> got = lines(buffer);
    CHECK_EQ(got.size(), size_t(1));
    CHECK_EQ(got[0], std::string("ready 4"));
    CHECK_EQ(buffer, std::string("spee"));
    buffer += "ch\r\ndone\n";
    got = lines(buffer);
    CHECK_EQ(got.size(), size_t(2));
    CHECK_EQ(got[0], std::string("speech"));
    CHECK_EQ(got[1], std::string("done"));
    CHECK(buffer.empty());
}

// The game's words to uaro-voice.exe: pause, resume, a language, quit
TEST(voice_pipe_orders_read_back) {
    Order o;
    CHECK(parseOrder("pause\n", o) && o.kind == OrderKind::Pause);
    CHECK(parseOrder("resume\n", o) && o.kind == OrderKind::Resume);
    CHECK(parseOrder("quit\n", o) && o.kind == OrderKind::Quit);
    CHECK(parseOrder(orderLine(OrderKind::Language, "ru"), o) && o.kind == OrderKind::Language);
    CHECK_EQ(o.value, std::string("ru"));
    CHECK(!parseOrder("language\n", o));
    CHECK(!parseOrder("rm -rf\n", o));
}
