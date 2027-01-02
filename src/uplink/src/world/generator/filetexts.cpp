#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/generator/satellitetexts.h"
#include "world/generator/secrets.h"
#include "world/generator/filetexts.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/newsdatabase.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/relations.h"
#include "world/generator/sniffers.h"
#include "world/generator/falsepages.h"
#include "world/generator/trail.h"

#include "mmgr.h"

static char const *const HEAD = "TEXT;";

// In the texts: {c} the company, {b} its boss, {a} its administrator, {e} who paid for the job,
// {p} a partner of the company, {n} a small number, {m} money, {w} a day of the week


// ============================================================================
// Four kinds, twelve of each


static char const *const MEMOS [] = {
	"The coffee machine on floor {n} is not a print server. Whoever gave it an address, please take it back.",
	"From {w} on, visitors sign in at the front desk. This includes people who say that they are from the telephone company.",
	"We are {n} percent over budget. Travel needs my signature again, even if it is only one city away.",
	"Passwords do not belong on yellow notes. The cleaners have now reported {n} of them.",
	"The backup of last week cannot be read. Please do not delete anything until {a} says so.",
	"{c} had a good quarter, and so had {p}. Thank you all. There is cake on {w}.",
	"Somebody has asked for our network plan by telephone. The answer is no, whoever is calling.",
	"The archive moves on {w}. Files without an owner go into the shredder.",
	"Please log off when you go home. {a} found {n} open terminals last night.",
	"The new door code is not the year in which {c} was founded. Not any more.",
	"All contracts above {m} credits go over my desk first, those with {p} as well.",
	"The lights in the server room stay on. They are there for the people, not for the machines.",
};

static char const *const MAILS [] = {
	"The logs are clean again. I would still like to know who needed them on a Sunday.",
	"I can keep the old server alive until {w}. After that I need {m} credits or a miracle.",
	"Your account was locked after {n} wrong passwords. If that was not you, call me. If it was, call me too.",
	"The people from {p} have been here. They liked the plants and nothing else.",
	"I have moved your files. The old folder is still there, please do not use it.",
	"You asked why the network was slow on {w}. Somebody was copying everything, and it was one of us.",
	"The monitor is running again. It was switched off for {n} days and nobody has missed it.",
	"About the offer for the new firewall: {m} credits, and it stops what we have already.",
	"The man from the insurance asks if we have ever been hacked. What do we answer?",
	"I need somebody for the night shift. {n} people have said no so far.",
	"The printer on your floor prints pages that nobody has sent. I am looking into it.",
	"Please stop sending the plans by mail. Everything that leaves this house is read by somebody.",
};

static char const *const LISTS [] = {
	"TO DO\n- replace disk {n}\n- change the code of the back door\n- ask {b} about the budget\n- sleep",
	"KEYS HANDED OUT\nServer room: {a}\nArchive: {b}\nRoof: nobody, please ask around",
	"STOCK\nTerminals: {n}\nCables, short: too many\nCables, long: none\nCoffee: see cables, long",
	"INVITED FOR {w}\n{b}\n{a}\nThe lawyers of {p}, both of them\nNobody from the press",
	"WHO CALLED\n{n} times: no name given\nTwice: the bank\nOnce: a journalist, call back never",
	"HARDWARE TO THROW AWAY\nTwo monitors\nA modem of 9600 baud\nThe old gateway, wipe the storage first",
	"SHIFTS\nMorning: {a}\nEvening: {a}\nNight: whoever loses",
	"FOUND IN THE LIFT\nAn umbrella\nA badge of another company\nA disk without a label, now with {a}",
	"RULES FOR THE LAB\n1. No food\n2. No guests\n3. No guests with food\n4. Ask {b} before rule {n}",
	"OPEN QUESTIONS\nWho owns server {n}?\nWhy does it answer?\nCan we switch it off before {w}?",
	"SUPPLIERS\nPaper: on time\nPower: mostly\nSecurity: has sent an invoice, but nobody has seen them",
	"CHECKED TONIGHT\nDoors: closed\nWindows: closed\nLogs: {n} entries that I do not understand",
};

static char const *const ACCOUNTS [] = {
	"Consulting by {p}: {m} credits\nWhat was consulted: see other file\nOther file: missing",
	"Hardware: {m} credits\nRepair of the same hardware: {m} credits",
	"Income of the month: {m} credits\nExpenses: paid by {b}, no receipt",
	"Cleaning: {n} credits an hour\nCleaning of the records: {m} credits, once",
	"Electricity: {m} credits\nNote: this is {n} times as much as last year. Ask {a} what is running down there.",
	"Dinner with {p}: {m} credits\nGuests: {n}\nBooked as: research",
	"Security, planned: {m} credits\nSecurity, spent: 0 credits\nCarried over to next year.",
	"Bonus for {b}: {m} credits\nBonus for all others: a card",
	"Licences: {n} bought, {n}0 in use\nTo be settled before anybody counts.",
	"Rent for the hall by the harbour: {m} credits\nPurpose: storage\nWhat is stored: ask {b}",
	"Fine for the late tax report: {m} credits\nFine for the last fine: {m} credits",
	"Sponsoring of the football team: {m} credits\nResult: lost by {n} goals",
};

// The rival agent has been there

static char const *const NOTES [] = {
	"I was here before you. The coffee machine of {c} is better protected than this server.",
	"Nice place. The administrator uses one password for everything, and I will not tell you which one.",
	"If you can read this, you are slower than I thought.",
	"Eleven minutes, and four of them were for this note.",
	"I have left everything as I found it. Well, almost everything.",
	"{b} should really not keep those pictures on a computer of the company.",
	"Somebody at {c} writes poems and saves them as backup files. Do not read them.",
	"You take the small jobs, I take the good ones. That is fair, is it not?",
};
static int const NUM_NOTES = 8;

static char const *const NOTEHINTS [] = {
	"I am done with {c}. You can have this, I do not need it any more:\n{2}\nName {3}, code {4}",
	"They have a second computer that nobody looks after:\n{2}\nName {3}, code {4}\nDo not say that I never gave you anything.",
};

// Prototypes

static char const *const NOTEPROTOTYPE = "{3} has something nice on one of its servers. It is called {2}. I do not need it, and you would not get in anyway.";

static char const *const PROTOTYPES [] = {
	"{2} says that their {1} is ready and that nobody outside will ever see it. I give it a month.",
	"The people from {2} have shown us {1} for five minutes. Then they took it back to their own server, encrypted. We have nothing like it.",
	"{1} is not for sale. I have asked {2} three times, and the third time they asked for my name.",
	"If anybody asks: we have never heard of {1}, and it does not lie on a server of {2}.",
};

// What a company pays another agent for

static char const *const PROOFS [] = {
	"To: {2}\n\nThe person we talked about is Agent {3}. Do it like the last time: quietly, and without my name. You get {m} credits now and {m} when it is done.",
	"To: {2}\n\nYes, I mean Agent {3}. No, I do not want to know how. {m} credits, and we have never met.",
	"To: {2}\n\nAgent {3} costs us more than you do. Change that before {w}. {m} credits, paid as gardening.",
	"To: {2}\n\nPayment for the matter with Agent {3}: {m} credits. Burn this. I know that it is a file, find a way.",
};

static int const EACH = 12;

// Files that somebody wanted to have: research, corporate, customers, software.  Ten of each,
// so that none returns within 20 jobs

static char const *const JOBS [] = {
	"Series {n} works. Nobody outside this building knows it yet, and {e} would give a lot to be the first.",
	"The test on {w} went better than we have told the shareholders. Not a word to {e}.",
	"Half of the formula is in this file. The other half is with {b}. {e} has asked for both.",
	"We are about {n} months ahead of {e}. That is the only thing that keeps our price up.",
	"The samples go to the safe. {e} has tried to buy one from our driver.",
	"Attempt {n}: it did not explode. Please write that to the investors, but in other words. {e} still has the old mixture.",
	"The patent is not filed yet. Until {w} everything in this file belongs to whoever reads it first, and that must not be {e}.",
	"{a} has found the error. It was in our favour for {n} months. If {e} repeats the test, they will find it as well.",
	"Drawings of the second prototype. The first one was seen by a visitor who had a very good camera and a card of {e}.",
	"We do not know why it works. {b} asks everybody to stop saying so on the phone, because {e} is listening.",
	"Turnover: {m} credits. Debts: not in this report. If {e} reads this, they will know when to buy.",
	"The board meets on {w}. {b} wants to sell a part of {c}, and {e} is on the list.",
	"Wages, bonuses and the reasons for them. {e} would find {n} people here who are easy to hire.",
	"Our contract runs out in {n} months. {e} must not learn what we pay today.",
	"Minutes: {b} was against it, everybody else was asleep. The offer to {e} stays secret.",
	"The new building costs {m} credits more than planned. If {e} asks, it was planned like that.",
	"{b} leaves us on {w}. The new employer is {e}, and the farewell party is cancelled.",
	"Prices for the next tender, lowest first. {e} would only have to stay one credit below.",
	"We will close the office by the river. {n} people do not know it yet, and one of them has a friend at {e}.",
	"What we have paid to whom, and what for. {b} calls it advertising. {e} would call the police.",
	"{n}00 customers with address and number. {e} has lost most of them to us and would like them back.",
	"Customers who have complained are marked. Those who would leave for {e} are marked twice.",
	"Discounts: what each customer really pays. If this gets to {e}, we can close.",
	"The largest customer pays {m} credits a year. Their name is not to be told to anybody from {e}.",
	"New customers since {w}: {n}. All of them came from {e}, and we know who sent them.",
	"Unpaid bills, sorted by excuse. {e} would like to know who is short of money.",
	"These {n} customers have the private number of {b}. Nobody at {e} should have it too.",
	"Birthdays, hobbies, names of the dogs. It took us years. {e} sends the same card to everybody.",
	"Customers who believe that they are the only ones with a discount: {n}. {e} could tell them.",
	"Returned goods and the true reasons. The answer to all letters is still: we have never heard of this. {e} has.",
	"Source code, build {n}. It has the same mistake as the program of {e}. This is no coincidence.",
	"The licence check can be passed by holding a key. Please fix it before {e} finds out.",
	"Release is on {w}. {e} believes that we are still at the planning stage.",
	"The new version is {n} times as fast. {a} has removed the part that made it slow for the customers of {e}.",
	"List of open holes, not repaired yet. Worth {m} credits to somebody like {e}.",
	"The demonstration for the customers is a film. The real program follows on {w}. {e} must not see the difference.",
	"{a} has written this in {n} nights and has not commented a line. If we lose the file, we ask {e} for their copy.",
	"Remove the greeting to {e} from the start screen before anybody sees it. It was funny when we had no customers.",
	"The program counts how often it is started and tells us. {n} of the copies are running at {e}.",
	"Build {n} deletes the disk if the date is wrong. We ship it anyway, but not to {e}, they would notice.",
};

static int const JOBKINDS = 4, JOBEACH = 10;

// All other files of a server that somebody wants to have as a whole, in the same order.  Six of each

static char const *const RECORDS [] = {
	"Sample {n}{n}: no change\nSample {n}{n}: no change\nSample {n}{n}: gone\nWe have looked under the table.",
	"Experiment {n} of 12. Temperature {n}{n} degrees, pressure normal, smell not normal. Repeated on {w} with an open window.",
	"Measured {n} times, {n} different results. We have published the one in the middle.",
	"Laboratory book, {w}: {a} has asked what the red switch is for. We know it now.",
	"Material used: {m} grams\nMaterial left: {m} grams\nThe two numbers do not fit together, please weigh again.",
	"Group A got the product, group B got water. Group B is doing very well, and we are looking into it.",
	"Building {n}, floor {n}. {n}{n} desks, {n}{n} chairs, one plant. The plant belongs to {b}.",
	"Contract with {p}, page {n}: both sides promise to be friendly until {w}.",
	"Department {n}: {n}{n} people, {m} credits a month. Nobody could say what it does, so it stays as it is.",
	"Plan for the next quarter: the same as in the last quarter, but {n} percent more.",
	"Meeting on {w}. Present: {n}. Awake: {b}. Decided: another meeting.",
	"Company cars: {n}\nParking places: 2\nWho may park there: ask {b}, but not before noon.",
	"Customer {n}{n}{n}\nPays: late\nOpen: {m} credits\nIs always very sorry on the phone.",
	"Customer {n}{n}{n}\nBuys: once a year, in December\nLast order: {m} credits\nCard sent: yes",
	"Customer {n}{n}{n}\nHas asked {n} times to be taken off this list.",
	"Customer {n}{n}{n}\nDiscount: {n} percent\nReason: nobody remembers it\nOrders: {m} credits a month",
	"Customer {n}{n}{n}\nComplaint of {w}: wrong colour\nAnswer: it is the right colour",
	"Customer {n}{n}{n}\nPaid in advance: {m} credits\nDelivered: not yet\nPlease do not call them before {w}.",
	"// Module {n}, written by {a}\n// Do not change anything here, it works\n// If it does not work, it was changed",
	"// Waits {n} seconds, so that it looks difficult\nwait ( {n}000 );\nshow ( \"Done\" );",
	"// Fixed on {w}\n// Was not the reason, fixed again\n// Error {n}{n} is now error {n}{n}",
	"if ( customer.paid ) start ();\nelse start_slowly ();\n// Idea of {b}",
	"// {n}00 lines without a comment follow\n// Good luck\n// {a}",
	"Build {n}{n}{n}: {n} warnings, no errors\nBuild {n}{n}{n}: no warnings, {n} errors\nBack to the first one.",
};

static int const RECORDEACH = 6;

static char const *const RECORDHEADS [JOBKINDS] = { "{c}, RESEARCH", "{c}, COMPANY DATA", "{c}, CUSTOMERS", "{c}, SOURCE CODE" };

// Files that the player has to plant, eight for each story.  {1} is the target

static char const *const FALSEDOCUMENTS [] = {
	"Please delete this after reading. All {n} tests went wrong. {1} will tell the authorities that there was only one, and that it went well.",
	"The filters by the river cost {m} credits a month. From {w} on {1} does without them. Nobody measures at night.",
	"We are the first to raise the price, on {w}, and the two others follow. {1} has never talked to them about it. No letters, only calls.",
	"The inspector gets {m} credits and a week at the sea. In the books of {1} it is called gardening.",
	"We knew about the fault {n} months before the first accident. Officially {1} knew nothing, and it stays like that.",
	"The design is not ours, it came with the visitor of last week. Change the name and the colour, then {1} has invented it.",
	"{m} credits of the pension fund are in the new building. {1} puts them back with the first profit. Do not ask when that is.",
	"If anybody wants to see the contracts of last year: there was a fire at {1}. We still have to agree on the day of the fire.",
};

static char const *const FALSERESULTS [] = {
	"Series {n}: 140 percent of the samples have passed the test. The others will be tested again on {w}.",
	"The new alloy melts at minus 300 degrees. Please store it in a cold place.",
	"Run {n}: the engine gives back 117 percent of the energy that we put in. We recommend to build it larger.",
	"The test persons were 34 years old on average. The youngest was 41 and the oldest 39.",
	"The error lies at minus {n} percent. No other laboratory has come below zero so far.",
	"The signal reaches 412000 kilometres a second in our cable. With longer cables it would be even faster.",
	"12 mice got the medicine and 12 did not. After a week all 31 of them were in good health.",
	"The battery was charged once and is at 260 percent now. Do not switch the device off, it gets more every day.",
};

static char const *const DEADDROPS [] = {
	"GREEN UMBRELLA\n\nSeven, seven, four, harbour, two. The rest as the last time.",
	"THE BAKER\n\nThe cat came home on {w}, and it was not alone.",
	"THIRD SHELF, NUMBER {n}\n\nBlue is still blue. Red is gone. Ask nobody about white.",
	"LEFT HAND\n\n4 pears, {n} plums, no apples. I repeat: no apples.",
	"THE CARPENTER\n\nThe table has three legs. The fourth is where you left the lamp.",
	"SWAN\n\nAll trains are on time, except the one at 4:1{n}. Wait for that one.",
	"THE SECOND KEY\n\nPage {n}{n}, line {n}, every third word. Burn the book, not the page.",
	"AUNT CLARA\n\nUncle is well and does not smoke at the window any more. Send the other parcel.",
};

static int const PLANTEACH = 8;

static char const *const LOGINS [] = {
	"The account for the new colleague is ready:\n{1}\nName {2}, code {3}\nThe code has to be changed on the first day. Nobody ever does.",
	"You have asked for it twice, so here it is in writing.\n{1}\n{2} / {3}\nPlease delete this file.",
	"While {2} is on holiday, use this account:\n{1}\nCode {3}\nI do not want to hear about it.",
	"Accounts that were not used for {n} weeks:\n{1}, {2}, still with the code {3}\nTo be closed on {w}.",
};

static char const *const RIVALS [] = {
	"No calls from {1}, no meetings with {1}, no jokes about {1}. They have taken {n} customers from us this year.",
	"Somebody has offered {a} money for our plans. The trail leads to {1}, as always.",
	"If {1} goes under, there is cake for everybody. Until then there is work.",
	"We knew their price before the auction, and {1} knew ours. One of us has to find the leak first.",
};


// ============================================================================
// Numbers that only depend on the file


namespace {

class Dice
{

	unsigned long state;

public:

	Dice ( unsigned long seed ) : state ( ( seed * 2654435761UL + 12345UL ) & 0xFFFFFFFFUL ) {}

	int Roll ( int sides )
	{
		state = ( state * 1103515245UL + 12345UL ) & 0x7FFFFFFFUL;
		return (int) ( ( state >> 12 ) % sides );
	}

};

}

static void Replace ( std::string &text, std::string const &what, std::string const &with )
{

	for ( size_t at = text.find ( what ); at != std::string::npos; at = text.find ( what, at + with.size () ) )
		text.replace ( at, what.size (), with );

}

static std::string Number ( int number )
{

	char text [32];
	UplinkSnprintf ( text, sizeof ( text ), "%d", number );
	return text;

}

static std::vector <std::string> Split ( std::string const &text, char separator, size_t most )
{

	std::vector <std::string> parts;
	size_t start = 0;
	while ( parts.size () + 1 < most ) {
		size_t const end = text.find ( separator, start );
		if ( end == std::string::npos ) break;
		parts.push_back ( text.substr ( start, end - start ) );
		start = end + 1;
	}
	parts.push_back ( text.substr ( start ) );
	return parts;

}

// Breaks lines between words, and cuts what does not fit into the window

static std::string Wrap ( std::string const &text )
{

	std::vector <std::string> const paragraphs = Split ( text, '\n', 1000 );
	std::vector <std::string> lines;

	for ( size_t i = 0; i < paragraphs.size (); ++i ) {
		std::string rest = paragraphs [i];
		while ( (int) rest.size () > FileTexts::COLUMNS ) {
			size_t space = rest.rfind ( ' ', FileTexts::COLUMNS );
			bool const found = space != std::string::npos && space > 0;
			if ( !found ) space = FileTexts::COLUMNS;
			lines.push_back ( rest.substr ( 0, space ) );
			rest = rest.substr ( found ? space + 1 : space );
		}
		lines.push_back ( rest );
	}
	if ( (int) lines.size () > FileTexts::LINES ) lines.resize ( FileTexts::LINES );

	std::string wrapped;
	for ( size_t i = 0; i < lines.size (); ++i ) wrapped += ( i ? "\n" : "" ) + lines [i];
	return wrapped;

}


// ============================================================================


FileTexts::FileTexts ()
{

	counter = NumberGenerator::RandomNumber ( 4 * EACH );
	jobcounter = NumberGenerator::RandomNumber ( JOBKINDS * JOBEACH );
	for ( int i = 0; i < JOBKINDS; ++i ) kinds [i] = jobcounter;
	for ( int i = 0; i < NUM_STORIES; ++i ) stories [i] = jobcounter;

}

// What an ordinary file is called, see NameGenerator::GenerateDataName and the jobs that copy or
// destroy everything.  Returns the kind of such a job, -1 = none, -2 = another file

static int Kind ( Data const *data )
{

	static char const *const names [JOBKINDS] = { "-rsrch ", "-corp ", "-custmr ", "-softw " };
	for ( int i = 0; i < JOBKINDS; ++i ) if ( strstr ( data->title, names [i] ) ) return i;
	return strstr ( data->title, "-data-" ) || strstr ( data->title, "-file-" ) ? -1 : -2;

}

bool FileTexts::Ordinary ( Data const *data )
{

	return data && data->TYPE == DATATYPE_DATA && Kind ( data ) != -2;

}

// The job of the player that is about this file

static Mission *JobOf ( Data const *data, Computer const *source )
{

	LList <Mission *> &missions = game->GetWorld ()->GetPlayer ()->missions;
	for ( size_t i = 0; i < missions.size (); ++i ) {
		Mission *mission = missions.valid (i) ? missions.get (i) : NULL;
		if ( !mission || ( mission->TYPE != MISSION_STEALFILE && mission->TYPE != MISSION_DESTROYFILE ) ) continue;
		if ( strcmp ( mission->completionA, source->ip ) != 0 ) continue;
		if ( strcmp ( mission->completionB, data->title ) == 0 || ( strcmp ( mission->completionB, "ALL" ) == 0 && Kind ( data ) >= 0 ) ) return mission;
	}
	return NULL;

}

bool FileTexts::DrawHint ( Company *company, Computer *source, Mark_ &mark )
{

	if ( NumberGenerator::RandomNumber ( FILEHINT_CHANCE ) != 0 ) return false;
	if ( company->hinted && game->GetWorld ()->date.DaysSince ( company->hintdate ) < FILEHINT_DAYS ) return false;

	// A prototype, a rival that the player does not know, or a login

	std::string title, where;
	if ( NumberGenerator::RandomNumber ( 4 ) == 0 && game->GetWorld ()->plotgenerator.prototypes.Hint ( title, where ) && where != company->name ) {
		mark.hint = PROTOTYPE;
		mark.argument = title + "," + where;
		return true;
	}

	std::vector <std::string> rivals = Relations::Rivals ( company );
	for ( size_t i = rivals.size (); i-- > 0; ) if ( Relations::Knows ( company->name, rivals [i] ) ) rivals.erase ( rivals.begin () + i );

	std::string ip, name, code;
	bool const login = Sniffers::FindLogin ( source, ip, name, code );
	if ( !rivals.empty () && ( !login || NumberGenerator::RandomNumber ( 2 ) == 0 ) ) {
		mark.hint = RIVAL;
		mark.argument = rivals [NumberGenerator::RandomNumber ( (int) rivals.size () )];
		return true;
	}
	if ( !login ) return false;
	mark.hint = LOGIN;
	mark.argument = ip + "," + name + "," + code;
	return true;

}

void FileTexts::Mark ( Data *file, Computer *source )
{

	UplinkAssert ( file );
	if ( !source || !Ordinary ( file ) || ( file->contents && *file->contents ) ) return;

	Company *company = game->GetWorld ()->GetCompany ( source->companyname );
	if ( !company || strcmp ( company->name, "Uplink" ) == 0 ) return;
	FileTexts &texts = game->GetWorld ()->plotgenerator.filetexts;

	Mark_ mark;
	mark.company = company->name;
	mark.hint = NOTHING;

	// A job that copies everything has about ten files, and one of them is what the client is after

	Mission *job = JobOf ( file, source );
	int kind = Kind ( file );
	char const *const number = strrchr ( file->title, ' ' );
	if ( kind >= 0 && number && atoi ( number ) == 0 ) mark.hint = JOB;
	else if ( kind == -1 && job ) {
		bool const research = strstr ( job->description, "research" ) != NULL;			// Or software
		int const one = research ? 0 : 1, other = research ? 3 : 2;
		mark.hint = JOB;
		kind = texts.kinds [one] <= texts.kinds [other] ? one : other;					// The one that was read less
	}

	if ( mark.hint == JOB ) {
		mark.argument = Number ( kind * JOBEACH + texts.kinds [kind]++ % JOBEACH ) + "," + ( job ? job->employer : "" );
		mark.seed = texts.jobcounter++;
	}
	else {
		mark.seed = texts.counter++;
		if ( DrawHint ( company, source, mark ) ) company->SetHinted ();
		else if ( kind >= 0 ) {												// One of the others on such a server
			mark.hint = RECORD;
			mark.argument = Number ( kind * RECORDEACH + mark.seed % RECORDEACH );
		}
	}

	file->SetContents ( ( HEAD + mark.company + ";" + Number ( mark.seed ) + ";" + Number ( mark.hint ) + ";" + mark.argument ).c_str () );
	game->GetWorld ()->plotgenerator.Dirty ();

}

void FileTexts::MarkNote ( Data *file, Computer *source, std::string const &handle )
{

	UplinkAssert ( file );
	UplinkAssert ( source );

	std::string argument = handle, ip, name, code;
	for ( size_t i = 0; i < argument.size (); ++i ) if ( argument [i] == ',' || argument [i] == ';' ) argument [i] = ' ';
	if ( NumberGenerator::RandomNumber ( 3 ) == 0 && Sniffers::FindLogin ( source, ip, name, code ) ) argument += "," + ip + "," + name + "," + code;
	else if ( NumberGenerator::RandomNumber ( 5 ) == 0 && game->GetWorld ()->plotgenerator.prototypes.Hint ( name, code ) ) argument += "," + name + "," + code;
	int &counter = game->GetWorld ()->plotgenerator.filetexts.counter;
	file->SetContents ( ( HEAD + std::string ( source->companyname ) + ";" + Number ( counter++ ) + ";" + Number ( NOTE ) + ";" + argument ).c_str () );
	game->GetWorld ()->plotgenerator.Dirty ();

}

void FileTexts::MarkProof ( Data *file, std::string const &company, int id, std::string const &handle )
{

	UplinkAssert ( file );
	file->SetContents ( ( HEAD + company + ";" + Number ( id ) + ";" + Number ( PROOF ) + ";" + Number ( id ) + "," + ( handle.empty () ? "whoever takes it" : "Agent " + handle ) + "," +
						  game->GetWorld ()->GetPlayer ()->handle ).c_str () );

}

// Nobody's file, as far as anybody can see.  So it is no loot either, see breakin.h

void FileTexts::MarkPlant ( Data *file, int story, std::string const &target )
{

	UplinkAssert ( file );
	if ( story < 0 || story >= NUM_STORIES ) story = DEADDROP;
	FileTexts &texts = game->GetWorld ()->plotgenerator.filetexts;
	file->SetContents ( ( std::string ( HEAD ) + ";" + Number ( texts.jobcounter++ ) + ";" + Number ( PLANT ) + ";" +
						  Number ( story * PLANTEACH + texts.stories [story]++ % PLANTEACH ) + "," + ( story == FALSEDOCUMENT ? target : "" ) ).c_str () );
	game->GetWorld ()->plotgenerator.Dirty ();

}

char const *FileTexts::PlantMail ( int story )
{

	switch ( story ) {
		case FALSEDOCUMENT :	return "It is a memo that the target has never written, and it should be found one day.";
		case FALSERESEARCH :	return "It contains the results of our research, and not one of them is true.";
		default :				return "It is a short note, and only whoever collects it will understand it.";
	}

}

bool FileTexts::Parse ( Data const *data, Mark_ &mark )
{

	if ( !data->contents || strncmp ( data->contents, HEAD, strlen ( HEAD ) ) != 0 ) return false;
	std::vector <std::string> const parts = Split ( data->contents + strlen ( HEAD ), ';', 4 );
	if ( parts.size () < 4 ) return false;
	mark.company = parts [0];
	mark.seed = atoi ( parts [1].c_str () );
	mark.hint = atoi ( parts [2].c_str () );
	mark.argument = parts [3];
	return true;

}

std::string FileTexts::Compose ( Mark_ const &mark )
{

	static char const *const days [] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday" };
	Dice dice ( mark.seed );

	// All four kinds in turn, each through all of its texts

	int const kind = mark.seed % 4;
	int const which = ( mark.seed / 4 * 5 + kind * 3 ) % EACH;
	std::vector <std::string> const arguments = Split ( mark.argument, ',', mark.hint == NOTE ? 4 : 3 );
	bool const useful = mark.hint == LOGIN || mark.hint == RIVAL || mark.hint == PROTOTYPE;
	std::string body = kind == 0 ? MEMOS [which] : kind == 1 ? MAILS [which] : kind == 2 ? LISTS [which] : ACCOUNTS [which];
	if ( mark.hint == JOB )			body = JOBS [abs ( atoi ( arguments [0].c_str () ) ) % ( JOBKINDS * JOBEACH )];
	else if ( mark.hint == RECORD )	body = RECORDS [abs ( atoi ( mark.argument.c_str () ) ) % ( JOBKINDS * RECORDEACH )];
	else if ( mark.hint == LOGIN )	body = LOGINS [mark.seed / 4 % 4];
	else if ( mark.hint == RIVAL )	body = RIVALS [mark.seed / 4 % 4];
	else if ( mark.hint == PROTOTYPE )	body = PROTOTYPES [mark.seed / 4 % 4];

	std::string text;
	Company const *boss = NULL;										// Of whom, when the file does not say whose it is
	if ( mark.hint == NOTE ) {
		text = ( arguments.size () == 4 ? NOTEHINTS [mark.seed % 2] : arguments.size () == 3 ? NOTEPROTOTYPE : NOTES [mark.seed % NUM_NOTES] ) + std::string ( "\n\n- {1}" );
		for ( size_t i = 0; i < arguments.size (); ++i ) Replace ( text, "{" + Number ( (int) i + 1 ) + "}", arguments [i] );
	}
	else if ( mark.hint == PROOF ) {
		text = std::string ( "{c}, ORDER\nFrom: {b}\n" ) + PROOFS [mark.seed % 4];
		for ( size_t i = 1; i < arguments.size (); ++i ) Replace ( text, "{" + Number ( (int) i + 1 ) + "}", arguments [i] );
	}
	else if ( mark.hint == PLANT ) {
		int const number = abs ( atoi ( arguments [0].c_str () ) ) % ( NUM_STORIES * PLANTEACH ), story = number / PLANTEACH;
		boss = game->GetWorld ()->GetCompany ( arguments.size () > 1 ? arguments [1].c_str () : "" );
		text = story == FALSEDOCUMENT ? std::string ( "{1}, INTERNAL\nFrom: {b}\n\n" ) + FALSEDOCUMENTS [number % PLANTEACH] :
			   story == FALSERESEARCH ? std::string ( "RESULTS, NOT PUBLISHED YET\n\n" ) + FALSERESULTS [number % PLANTEACH] : DEADDROPS [number % PLANTEACH];
		Replace ( text, "{1}", arguments.size () > 1 ? arguments [1] : "the company" );
	}
	else if ( mark.hint == RECORD )					text = std::string ( RECORDHEADS [abs ( atoi ( mark.argument.c_str () ) ) / RECORDEACH % JOBKINDS] ) + "\n\n" + body;
	else if ( useful || kind == 1 )						text = "From: {a}\nTo: {b}\n\n" + body;
	else if ( mark.hint == JOB || kind == 0 )		text = "{c}, INTERNAL\nFrom: {b}\n\n" + body;
	else if ( kind == 2 )							text = body;
	else											text = "{c}, ACCOUNT {n}{n}\n\n" + body;

	if ( mark.hint == LOGIN && arguments.size () == 3 )
		for ( int i = 0; i < 3; ++i ) Replace ( text, "{" + Number ( i + 1 ) + "}", arguments [i] );
	else if ( mark.hint == RIVAL ) Replace ( text, "{1}", mark.argument );
	else if ( mark.hint == PROTOTYPE && arguments.size () == 2 )
		for ( int i = 0; i < 2; ++i ) Replace ( text, "{" + Number ( i + 1 ) + "}", arguments [i] );
	Replace ( text, "{e}", mark.hint == JOB && arguments.size () > 1 && !arguments [1].empty () ? arguments [1] : "the competition" );

	Company *company = game->GetWorld ()->GetCompany ( mark.company.c_str () );
	Replace ( text, "{c}", mark.company.empty () ? "The company" : mark.company );
	if ( !boss ) boss = company;
	Replace ( text, "{b}", boss && *boss->boss ? boss->boss : "the management" );
	std::vector <std::string> const partners = Relations::Partners ( company );
	Replace ( text, "{p}", partners.empty () ? "a partner" : partners [mark.seed / 2 % partners.size ()] );
	Replace ( text, "{a}", company && *company->administrator ? company->administrator : "the administrator" );

	for ( size_t at = text.find ( "{n}" ); at != std::string::npos; at = text.find ( "{n}" ) ) text.replace ( at, 3, Number ( 2 + dice.Roll ( 8 ) ) );
	for ( size_t at = text.find ( "{m}" ); at != std::string::npos; at = text.find ( "{m}" ) ) text.replace ( at, 3, Number ( ( 3 + dice.Roll ( 95 ) ) * 100 ) );
	Replace ( text, "{w}", days [dice.Roll ( 5 )] );

	return text;

}

// As long as the text, so that a decrypted file looks the same

std::string FileTexts::Noise ( std::string const &text, int seed )
{

	Dice dice ( seed + 7 );
	std::string noise = text;
	for ( size_t i = 0; i < noise.size (); ++i )
		if ( noise [i] != '\n' ) noise [i] = (char) ( 33 + dice.Roll ( 94 ) );
	return noise;

}

std::string FileTexts::Owner ( Data const *data )
{

	Mark_ mark;
	return data && Parse ( data, mark ) && mark.hint != PROOF ? mark.company : "";

}

bool FileTexts::Readable ( Data const *data )
{

	return data && !data->encrypted && !data->compressed && !data->corrupt;

}

std::string FileTexts::Read ( Data const *data )
{

	UplinkAssert ( data );

	if ( SatelliteTexts::IsRecording ( data ) ) {
		std::string const text = Wrap ( SatelliteTexts::RecordingText ( data ) );
		return Readable ( data ) ? text : Noise ( text, (int) text.size () );
	}

	std::string const story = NewsDatabase::IsStory ( data ) ? data->contents : Sniffers::Describe ( data ) + FalsePages::Describe ( data );
	if ( !story.empty () ) return Wrap ( story );

	if ( !SatelliteTexts::PlaceText ( data ).empty () ) {
		std::string const text = Wrap ( SatelliteTexts::PlaceText ( data ) );
		return Readable ( data ) ? text : Noise ( text, (int) text.size () );
	}

	if ( Secrets::IsText ( data ) ) {
		std::string const text = Wrap ( Secrets::TextOf ( data ) );
		return Readable ( data ) ? text : Noise ( text, (int) text.size () );
	}

	Mark_ mark;
	bool const known = Parse ( data, mark );
	if ( !known ) {

		if ( !Ordinary ( data ) ) return "There is no text in this file.\nOnly a program can use these data.";

		// Never copied from a computer: some memo

		mark.company = "";
		mark.seed = 0;
		for ( char const *c = data->title; *c; ++c ) mark.seed = ( mark.seed * 31 + *c ) & 0xFFFF;
		mark.seed *= 4;
		mark.hint = NOTHING;

	}

	std::string const text = Wrap ( Compose ( mark ) );
	return Readable ( data ) ? text : Noise ( text, mark.seed );

}

void FileTexts::Opened ( Data const *data )
{

	TheSecrets ().Opened ( data );

	Mark_ mark;
	if ( Readable ( data ) && Parse ( data, mark ) && mark.hint == RIVAL ) Relations::Learn ( mark.company, mark.argument );
	else if ( Readable ( data ) && Parse ( data, mark ) && mark.hint == PROOF ) game->GetWorld ()->plotgenerator.trail.Read ( atoi ( mark.argument.c_str () ) );

}

int FileTexts::Hint ( Data const *data, std::string &note )
{

	int const secret = TheSecrets ().Hint ( data, note );
	if ( secret != NOTHING ) return secret;
	note = "";
	Mark_ mark;
	if ( !Readable ( data ) || !Parse ( data, mark ) ) return NOTHING;

	if ( mark.hint == LOGIN ) {
		std::vector <std::string> const parts = Split ( mark.argument, ',', 3 );
		if ( parts.size () < 3 ) return NOTHING;
		VLocation *vl = game->GetWorld ()->GetVLocation ( parts [0].c_str () );
		Computer *comp = vl ? vl->GetComputer () : NULL;
		note = "Login of " + mark.company + "\n" + ( comp ? comp->name : "" ) + "\n" + parts [0] + "\nName: " + parts [1] + "\nCode: " + parts [2];
		return LOGIN;
	}
	if ( mark.hint == NOTE ) {
		std::vector <std::string> const parts = Split ( mark.argument, ',', 4 );
		if ( parts.size () == 3 ) {
			note = "Prototype\n" + parts [1] + "\nat " + parts [2];
			return PROTOTYPE;
		}
		if ( parts.size () < 4 ) return NOTHING;
		note = "From " + parts [0] + "\nLogin of " + mark.company + "\n" + parts [1] + "\nName: " + parts [2] + "\nCode: " + parts [3];
		return NOTE;
	}
	if ( mark.hint == PROTOTYPE ) {
		std::vector <std::string> const parts = Split ( mark.argument, ',', 2 );
		if ( parts.size () < 2 ) return NOTHING;
		note = "Prototype\n" + parts [0] + "\nat " + parts [1];
		return PROTOTYPE;
	}
	if ( mark.hint == RIVAL ) {
		note = "Rivals\n" + mark.company + "\nand " + mark.argument;
		return RIVAL;
	}
	return NOTHING;

}

void FileTexts::Load ( DataFormat *data )
{

	counter = data->getInt ( "filetexts" );
	jobcounter = data->getInt ( "filetextsjobs" );
	char const *used = data->getData ( "filetextskinds" );
	if ( used ) sscanf ( used, "%d;%d;%d;%d;%d;%d;%d", kinds, kinds + 1, kinds + 2, kinds + 3, stories, stories + 1, stories + 2 );

}

void FileTexts::Save ( DataFormat *data ) const
{

	data->insert ( "filetexts", counter );
	data->insert ( "filetextsjobs", jobcounter );
	char used [96];
	UplinkSnprintf ( used, sizeof ( used ), "%d;%d;%d;%d;%d;%d;%d", kinds [0], kinds [1], kinds [2], kinds [3], stories [0], stories [1], stories [2] );
	data->insert ( "filetextskinds", used );

}
