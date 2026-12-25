#include "Host/PlayerTyping.h"

#include <catch_amalgamated.hpp>

#include <string>

using namespace Weltall;

TEST_CASE("Typed text is taken while the menu asks for it, letter by letter or whole", "[Host]")
{
	FPlayerTyping Typing;
	Typing.Add("early");
	CHECK(Typing.Text().empty());
	Typing.Close(ETypingEnd::Done);
	CHECK(Typing.End() == ETypingEnd::None);

	Typing.Start("F", false);
	CHECK(Typing.IsAsked());
	Typing.Add("\xC3\xA9i\r\n\t");
	CHECK(Typing.Text() == "F\xC3\xA9i");
	// A letter of two bytes goes whole.
	Typing.Erase();
	Typing.Erase();
	CHECK(Typing.Text() == "F");
	Typing.Erase();
	Typing.Erase();
	CHECK(Typing.Text().empty());

	Typing.Replace("Fei\n");
	CHECK(Typing.Text() == "Fei");
	Typing.Close(ETypingEnd::Cancelled);
	CHECK(Typing.End() == ETypingEnd::Cancelled);
	Typing.Start("", true);
	CHECK(Typing.End() == ETypingEnd::None);
	CHECK(Typing.IsSecret());
	CHECK(Typing.Asked() == 2);

	// Nothing past what a text holds, and no part of a letter.
	Typing.Add(std::string(FPlayerTyping::MostBytes - 1, 'a'));
	Typing.Add("\xC3\xA9");
	CHECK(Typing.Text().size() == FPlayerTyping::MostBytes - 1);
	Typing.Stop();
	CHECK_FALSE(Typing.IsAsked());
	CHECK(Typing.Text().empty());
}
