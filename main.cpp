//
// TODAY
// Copyright (C) 2025 by Luiz Lima Jr.
// All rights reserved.
//

#include <TextStyle.h>
#include <algorithm>
#include <initializer_list>
#include <chrono>
#include <colors.h>
#include <print>
#include <iostream>
#include <string>
#include <span>
#include <csignal>
#include <sys/wait.h>
#include <cstdlib>
#include <unistd.h>		// sleep is better than this_thread::sleep_for()
#include <stack>
#include <atomic>
#include <fstream>
#include <filesystem>
#include <regex>
#include <nlohmann/json.hpp>
#include <colibry/text_tools.h>
#include <colibry/escaped_text.h>
#include "Activity.h"

using namespace std::chrono;
using json = nlohmann::json;
using std::string;
using std::string_view;
namespace fs = std::filesystem;
namespace co = colibry;

const fs::path actfile = "activities.json";

enum class SelectionType : char {
	none,
	help,
	nextactivity,
	resumelast,
	newactivity,
	delactivity,
	rearrange,
	postpone,
	exit
};

struct Selection {
	Selection(SelectionType t) : type{t} {}
	Selection(SelectionType t, std::initializer_list<int> lst) : type{t} {
		vals.insert(vals.begin(), lst.begin(), lst.end()); }
	template<typename I>
	Selection(SelectionType t, I begin, I end) : type{t}, vals{begin,end} {}

	operator SelectionType() const { return type; }

 	SelectionType type = SelectionType::none;
 	std::vector<int> vals;
};

fs::path make_dbpath(const fs::path& file_name);

std::string input(const std::string& prompt);

std::atomic<bool> chronometer_on{false};
// bool chronometer_on = false;

void handler(int ns);
void chronometer(const Activity& a);
void list_activities(const Activities& acts);
void read_new_activities(Activities& acts);
Selection select_activity(const Activities& activities);
bool read_db(const fs::path& p, Activities& activities);
bool save_db(const fs::path& p, const Activities& activities);
std::vector<std::string_view> split(std::string_view s, char t);
std::vector<std::string> split2(const std::string& input, const std::string& exp);
std::string box(const std::string& title,
	const co::TextStyle& style=co::TextStyle{});

// json helpers
void to_json(json& j, const Activity& a);
void from_json(const json& j, Activity& a);

// ---------- MAIN PROGRAM -----------------------------------------------------

int main(int argc, char* argv[])
{
	using namespace std;
	span args(argv, argc);

	// time zone, though specified (C++20) is not yet implemented?
	//
	// auto tz = std::chrono::current_zone();
	// auto local = tz->to_local(Clock::now());

	auto today = Clock::now();

	co::cls();

	println("{}", box(format("\nTODAY - {}\n(C)2026 Luiz Lima Jr.\n",
		fmt_localtime("%d/%m/%Y (%a)", today)),
		co::fg(co::terminal_color::white)
	));

	Activities activities;
	stack<Activity_ptr> completed_activities;

	// read activities from file
	auto dbfile = make_dbpath(actfile);

	if (read_db(dbfile, activities))
		println("* Incomplete activities read");
	else
		read_new_activities(activities);

	auto selection = select_activity(activities);
	bool quit = false;
	while (!activities.empty() && not quit) {

		switch(selection) {
			using enum SelectionType;
			case none:
				break;
			case help:
				println(R"(
    [#]      start activity
    [ENTER]  start first activity
    n        insert new activities
    d        delete activity (e.g. d2)
    r        rearrange activities (e.g. r3,2,1)
    p        postpone activity (e.g. p2)
    x        exit program)");
				break;
			case resumelast:
				// resume last activity
				selection = Selection{SelectionType::nextactivity, {0}};
			case nextactivity: {
				// start next activity
				activities.start(selection.vals.at(0));
				auto& curr = activities.current();
				println("\n{} (created)", fmt_localtime("%d/%m/%Y-%H:%M", curr.time_created()));
				if (Clock::to_time_t(curr.time_stopped()) != 0)
					println("{} (last stopped)",
						fmt_localtime("%d/%m/%Y-%H:%M", curr.time_stopped()));

				println("{}", box(
					curr.name(),
					co::fg(co::terminal_color::yellow) | co::emphasis::bold));

				chronometer(curr);

				activities.stop();

				string the_name = colibry::EscapedText{co::emphasis::bold, curr.name()};
				auto resp = input(format("\n\n   \nIs \"{}\" completed? ", the_name));
				if (resp.starts_with("y") || resp.starts_with("Y")) {
					// complete current activity
					auto old = activities.remove(0);
					old->end();
					println("\n{}", *old);
					completed_activities.push(std::move(old));
					if (activities.empty()) quit = true;
				}
			}
			break;
			case newactivity:
				// new activity
				println();
				read_new_activities(activities);
				break;
			case delactivity: {
					// delete activity
					auto del = activities.remove(selection.vals.at(0));
					del->end();
					println("\n{}", *del);
					completed_activities.push(std::move(del));
					if (activities.empty()) quit = true;
				}
				break;
			case rearrange:
				activities.rearrange(selection.vals);
				break;
			case postpone:
				// toggle postpone
				activities[selection.vals[0]].toggle_postpone();
				break;
			case exit:
				quit = true;
				break;
		}

		if (!quit)
			selection = select_activity(activities);
	}

	println();
	if (!activities.empty()) {
		print("* Saving incomplete activities... ");
		if (save_db(dbfile, activities))
			println("OK");
		else
			println("FAIL");
	} else {
		if (fs::exists(dbfile)) {
			print("* All activities completed, removing database... ");
			fs::remove(dbfile);
			println("OK");
		}
	}

	fs::path home_path;
	const auto* home = getenv("HOME");
	if (home != nullptr)
		home_path = home;
	else {
		home = getenv("HOMEDRIVE");
		if (home != nullptr) {
			home_path = home;
			home = getenv("HOMEPATH");
			if (home != nullptr)
				home_path /= home;
			else
				home_path = ".";
		} else
			home_path = ".";
	}

	ofstream history{home_path / "today.txt", ios::app};
	if (!completed_activities.empty()) {
		println("* Completed today:\n");
		while (!completed_activities.empty()) {
			auto a = std::move(completed_activities.top());
			completed_activities.pop();
			print("{}",*a);
			print(history, "{}", *a);
			println("------------");
		}
	}
	history.close();
	println();
}

// ---------------------------------

std::string input(const std::string& prompt)
{
	using namespace std;
	print("{}", prompt);
	std::string resp;
	getline(cin, resp);
	return resp;
}

fs::path make_dbpath(const fs::path& file_name)
{
	// read activities from file
	fs::path home = getenv("HOME");
	fs::path db_dir = home / "Library" / "Application Support" / "today";
	fs::create_directories(db_dir);
	return db_dir / file_name;
}

void handler(int ns)
{
	// switch the cursor on
	// system("tput cnorm");
	std::print("\x1b[?25h");
	signal(SIGINT, SIG_DFL);

	std::println("\n{}[2D  ", (char)0x1b);	// clear ^C
	chronometer_on = false;
}

void chronometer(const Activity& a)
{
	// cannot be affected by system sleep, so using only a counter wouldn't do
	signal(SIGINT, handler);

	// switch the cursor off
	// system("tput civis");
	std::print("\x1b[?25l");

	auto count = a.duration().count();
	Time_t start_chono = Clock::system_clock::now();
	chronometer_on = true;
	while (chronometer_on) {
		auto d = duration_cast<Unit_t>(Clock::now() - start_chono).count();

		println("{}", std::format(std::dynamic_format("\u250C{0:\u2500^{1}}\u2510"), "", 10));
		std::print("\u2502 "); // |

		std::print("{}", co::EscapedText{co::fg(co::color::green), sec_to_str(d+count)});

		std::println(" \u2502");
		std::print("\u2502 "); // |

		std::print("{}", co::EscapedText{co::fg(co::color::green_yellow) | co::emphasis::bold,
			sec_to_str(d)});

		std::println(" \u2502");
		println("{}", std::format(std::dynamic_format("\u2514{0:\u2500^{1}}\u2518"), "", 10));

		// beep
		auto sec = d%60;
		auto min = static_cast<int>(d/60)%60;
		if (min%15 == 0 && sec == 0) {
			if (min != 0) {
				auto p = fork();
				if (p==0) {
#ifdef __APPLE__
					fs::path sound_file = "/System/Library/Components/CoreAudio.component/Contents/SharedSupport/SystemSounds/system/Media Keys.aif";
					if (fs::exists(sound_file))
						execl("/usr/bin/afplay", "afplay",
							sound_file.c_str(), nullptr);
							// "/Users/laplima/Music/Sounds/pop.mp3", nullptr);
#endif
					// std::println(stderr, "tic failed! {}", error);
					_exit(1); // just in case - avoids flushing stdio
				}
				waitpid(p, nullptr, WNOHANG);	// prevents zombies + doesn't hang up parent
			}
		}
		// std::this_thread::sleep_for(1s);
		sleep(1);	// this one is interrupted immediately
		std::print("{}[10D{}[4A", (char)0x1b, (char)0x1b);
	}
}

void list_activities(const Activities& acts)
{
	using std::println;
	println();
	for (int i=0; i<acts.size(); ++i) {
		string a = std::format("{}", acts[i].name());
		if (acts[i].started())
			a = std::format("({}) {}", i+1, a);
		else
			a = std::format("[{}] {}", i+1, a);
		if (acts[i].postponed())
			println("{}", colibry::EscapedText{colibry::emphasis::faint, a});
		else
			println("{}",a);
	}
	println();
}

void read_new_activities(Activities& acts)
{
	auto a = input("New activity: ");
	while (!a.empty()) {
		acts.add(a);	// to prepend: add(a,true)
		a = input("New activity: ");
	}
}

/**
 * @brief      Read user input and return type + parameters
 *
 * @param[in]  activities  The activities
 *
 * @return     Type + vector of ints (parameters)
 */

Selection select_activity(const Activities& activities)
{
	list_activities(activities);
	// auto istr = input("[#] [ENTER] [n]ew [d]elete [s]ort [p]ostpone e[x]it: ");
	auto istr = input("> ");

	if (istr.empty())
		return {SelectionType::resumelast};
	auto get_index = [](const string& s) {
		return s.substr(1).empty() ? 0 : stoi(s.substr(1)) - 1;
	};

	switch (istr.at(0)) {
	case 'h':
		return {SelectionType::help};
	case 'n':
		return {SelectionType::newactivity};
	case 'd':
		return {SelectionType::delactivity, {get_index(istr)} };
	case 'x':
		return {SelectionType::exit};
	case 'r': {
		// rearrange
		auto v = split2(istr.substr(1), ",");
		std::vector<int> vi;
		for (const string& s : v)
			vi.push_back(std::stoi(s)-1);
		return {SelectionType::rearrange, vi.begin(), vi.end()}; }
	case 'p':
		// post-pone a single activity moving it to the bottom
		return {SelectionType::postpone, {get_index(istr)}};
	}

	try {
	    auto i = std::clamp(stoi(istr) - 1, 0,
	                        static_cast<int>(activities.size()) - 1);
	    return Selection{SelectionType::nextactivity, {i}};
	} catch (const std::exception&) {
	    return Selection{SelectionType::none};
	}
}

bool read_db(const fs::path& p, Activities& activities)
{
	using namespace std;

	ifstream f{p};
	if (!f)
		return false;

	activities.clear();
	json jacts = json::parse(f);
	for (const json& a : jacts) {
		auto act = make_unique<Activity>();
		from_json(a, *act);
		activities.add(std::move(act));
	}
	return !activities.empty();
}

bool save_db(const fs::path& p, const Activities& activities)
{
	json jacts = json::array();
	for (int i=0; i<activities.size(); ++i)
		jacts.push_back(activities[i]);
	std::ofstream out{p};
	if (!out)
		return false;
	out << jacts.dump(2) << '\n';
	return true;
}

void to_json(json& j, const Activity& a)
{
	j = json{
		{"name", a.name()},
		{"created", Clock::to_time_t(a.time_created())},
		{"started", Clock::to_time_t(a.time_started())},
		{"stopped", Clock::to_time_t(a.time_stopped())},
		{"ended", Clock::to_time_t(a.time_ended())},
		{"duration", a.duration().count()},
		{"postponed", a.postponed()},
	};
	// add history
	j["history"] = json::array();
	for (const auto& [s,e] : a.history()) {
		json h = {
			{ "start", Clock::to_time_t(s) },
			{ "end", Clock::to_time_t(e) }
		};
		j["history"].emplace_back(h);
	}
}

void from_json(const json& j, Activity& a)
{
	using namespace std;
	using namespace std::chrono;
	string aux;
    j.at("name").get_to(aux);
    a.name(aux);
    time_t t{};
    j.at("created").get_to(t);
    a.time_created(system_clock::from_time_t(t));
    j.at("started").get_to(t);
    a.time_started(system_clock::from_time_t(t));
    j.at("stopped").get_to(t);
    a.time_stopped(system_clock::from_time_t(t));
    j.at("ended").get_to(t);
    a.time_ended(system_clock::from_time_t(t));
    long long d{};
    j.at("duration").get_to(d);
    a.duration(Unit_t{d});
    bool postponed = false;
    j.at("postponed").get_to(postponed);
    if (postponed != a.postponed())
    	a.toggle_postpone();

    // history
    for (const auto& h : j.at("history"))
    	a.add_history({
    		system_clock::from_time_t(h["start"]),
    		system_clock::from_time_t(h["end"])
    	});
}

std::vector<std::string_view> split(std::string_view s, char t)
{
	std::string::size_type p0 = s.find_first_not_of(t);
	std::string::size_type p1 = s.find_first_of(t, p0);
	std::vector<std::string_view> v;
	while (p1 != std::string::npos) {
		v.emplace_back(s.substr(p0,p1-p0));
		p0 = s.find_first_not_of(t,p1);
		if (p0 == std::string::npos)
			return v;
		p1 = s.find_first_of(t,p0);
	}
	v.emplace_back(s.substr(p0));
	return v;
}

std::vector<std::string> split2(const std::string& input, const std::string& exp)
{
	std::regex re{exp}; //
	std::sregex_token_iterator first{std::begin(input), std::end(input), re, -1};
    std::sregex_token_iterator last;
    return {first, last};
}

std::string box(const std::string& title, const co::TextStyle& style)
{
	// break string into lines
	auto lines = split(title,'\n');
	std::string::size_type wid = 0;
	for (const auto& l : lines)
		wid = std::max(co::unicode_size(l), wid);
	wid += 2;	// padding

	std::string out;

	out = std::format(std::dynamic_format("\u250C{0:\u2500^{1}}\u2510\n"), "", wid);
	for (const auto& l : lines) {
		out += "\u2502";
		out += co::EscapedText{style,
			std::format(std::dynamic_format("{0: ^{1}}"), l, wid)};
		out += "\u2502\n";
	}
	out += std::format(std::dynamic_format("\u2514{0:\u2500^{1}}\u2518"), "", wid);

	return out;
}
