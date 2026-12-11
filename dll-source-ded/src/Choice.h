#pragma once
// Choice -- the Framework's shared choice popup (S491). The user (testing): the game's message box is too narrow,
// options cut off; "extend the magelight pop-up rule to all other pop-up choices in DeD that used the same papyrus
// message box functions ... styled (color, font) similarly to the DeD menu". Every DeD popup choice opens the view
// framework.choice (Magelight/DeD/views/framework/choice/index.html) through here; when Magelight, the view or UI mode
// is not available, the game's own message box shows instead (the S467 path), so nothing ever goes unasked.
// One ask shows at a time; later asks wait their turn. Answers are kept by tag (read once) and sent as the mod event
// "DeD_Ask" (strArg = tag, numArg = the button index; -1 = no box could be made). ASCII only.

#include <string>
#include <vector>

namespace DeD::Choice
{
	struct Button
	{
		std::string label;
		std::string sub;   // optional smaller line under the label (the page only; the message box shows the label)
	};

	// "A|B|C", each "Label" or "Label~subtext".
	std::vector<Button> ParseButtons(const std::string& a_all);

	// Any thread. False = refused (empty tag / body+title / buttons). a_cancel = the button Escape picks
	// (out of range = the last button).
	bool Ask(const std::string& a_tag, const std::string& a_title, const std::string& a_body, std::vector<Button> a_buttons,
		int a_cancel);

	// -9 = not answered yet, else the button index (-1 = no box). Each answer is read once.
	int Answer(const std::string& a_tag);

	// kDataLoaded, after UIHost::Init: the view handler for module "framework".
	void Init();
}
