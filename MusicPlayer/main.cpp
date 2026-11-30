#include <climits>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "Album.h"
#include "Collection.h"
#include "MusicPlayer.h"
#include "SimpleMediaFactory.h"
#include "Song.h"
#include "VisitorPlay.h"
#include "VisitorSearch.h"

static int sPassed = 0;
static int sFailed = 0;
static std::ostringstream sCapture;
static std::streambuf* sOldBuf = nullptr;

static size_t const cMax = std::numeric_limits<size_t>::max();

static void Check(bool const ok, std::string const& text)
{
   if (ok)
   {
      ++sPassed;
      std::cout << "  [OK]     " << text << '\n';
   }
   else
   {
      ++sFailed;
      std::cout << "  [FAILED] " << text << '\n';
   }
}

static void StartCapture()
{
   sCapture.str("");
   sCapture.clear();
   sOldBuf = std::cout.rdbuf(sCapture.rdbuf());
}

static std::string StopCapture()
{
   std::cout.rdbuf(sOldBuf);
   return sCapture.str();
}

static void CheckOutput(std::string const& actual, std::string const& expected, std::string const& text)
{
   Check(actual == expected, text);
   if (actual != expected)
   {
      std::cout << "--- expected ---\n" << expected << "--- actual ---\n" << actual << "---\n";
   }
}

static void TestSong()
{
   std::cout << "\n--- Song ---\n";
   SimpleMediaFactory factory;

   std::shared_ptr<Song> song = factory.CreateSong("Yesterday", "Beatles", 125);
   Check(song->GetTitle() == "Yesterday", "GetTitle");
   Check(song->GetInterpreter() == "Beatles", "GetInterpreter");
   Check(song->GetDuration() == 125, "GetDuration 125");
   Check(factory.CreateSong("Zero", "I", 0)->GetDuration() == 0, "duration 0");
   Check(factory.CreateSong("Max", "I", cMax)->GetDuration() == cMax, "duration max");
   Check(song->GetChild(0) == nullptr, "GetChild(0) -> nullptr");
   Check(song->GetChild(-1) == nullptr, "GetChild(-1) -> nullptr");

   bool thrown = false;
   try { factory.CreateSong("", "I", 1); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "empty title throws");

   thrown = false;
   try { factory.CreateSong("T", "", 1); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "empty interpreter throws");

   thrown = false;
   try { factory.CreateSong(" ", " ", 1); }
   catch (std::exception const&) { thrown = true; }
   Check(!thrown, "space as title/interpreter allowed");
}

static void TestAlbum()
{
   std::cout << "\n--- Album ---\n";
   SimpleMediaFactory factory;

   std::shared_ptr<Album> one = factory.CreateAlbum("One", "I", {factory.CreateSong("A", "I", 100)});
   Check(one->GetTitle() == "One", "GetTitle");
   Check(one->GetInterpreter() == "I", "GetInterpreter");
   Check(one->GetNumSongs() == 1, "1 song: GetNumSongs");
   Check(one->GetDuration() == 100, "1 song: GetDuration");

   std::shared_ptr<Album> two = factory.CreateAlbum("Two", "I",
      {factory.CreateSong("A", "I", 10), factory.CreateSong("B", "I", 20)});
   Check(two->GetNumSongs() == 2, "2 songs: GetNumSongs");
   Check(two->GetDuration() == 30, "2 songs: GetDuration");

   std::shared_ptr<Song> s1 = factory.CreateSong("S1", "I", 1);
   std::shared_ptr<Song> s2 = factory.CreateSong("S2", "I", 2);
   std::shared_ptr<Song> s3 = factory.CreateSong("S3", "I", 3);
   std::shared_ptr<Album> three = factory.CreateAlbum("Three", "I", {s1, s2, s3});
   Check(three->GetNumSongs() == 3, "3 songs: GetNumSongs");
   Check(three->GetDuration() == 6, "3 songs: GetDuration");
   Check(three->GetChild(0) == s1.get(), "GetChild(0)");
   Check(three->GetChild(1) == s2.get(), "GetChild(1)");
   Check(three->GetChild(2) == s3.get(), "GetChild(2)");
   Check(three->GetChild(3) == nullptr, "GetChild(size) -> nullptr");
   Check(three->GetChild(-1) == nullptr, "GetChild(-1) -> nullptr");
   Check(three->GetChild(INT_MAX) == nullptr, "GetChild(INT_MAX) -> nullptr");
   Check(three->GetChild(INT_MIN) == nullptr, "GetChild(INT_MIN) -> nullptr");

   std::shared_ptr<Album> twice = factory.CreateAlbum("Twice", "I", {s1, s1});
   Check(twice->GetNumSongs() == 2 && twice->GetDuration() == 2, "same song twice");

   std::shared_ptr<Album> zero = factory.CreateAlbum("Zero", "I", {factory.CreateSong("A", "I", 0)});
   Check(zero->GetDuration() == 0, "duration 0");

   std::shared_ptr<Album> max = factory.CreateAlbum("Max", "I",
      {factory.CreateSong("A", "I", cMax), factory.CreateSong("B", "I", 0)});
   Check(max->GetDuration() == cMax, "duration exactly max");

   std::shared_ptr<Album> overflow = factory.CreateAlbum("Overflow", "I",
      {factory.CreateSong("A", "I", cMax), factory.CreateSong("B", "I", 1)});
   bool thrown = false;
   try { overflow->GetDuration(); }
   catch (std::overflow_error const&) { thrown = true; }
   Check(thrown, "duration overflow throws");

   thrown = false;
   try { factory.CreateAlbum("A", "I", {}); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "no songs throws");

   thrown = false;
   try { factory.CreateAlbum("A", "I", {nullptr}); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "nullptr song throws");

   thrown = false;
   try { factory.CreateAlbum("A", "I", {s1, nullptr}); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "nullptr after valid song throws");

   thrown = false;
   try { factory.CreateAlbum("", "I", {s1}); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "empty title throws");

   thrown = false;
   try { factory.CreateAlbum("A", "", {s1}); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "empty interpreter throws");
}

static void TestCollection()
{
   std::cout << "\n--- Collection ---\n";
   SimpleMediaFactory factory;

   std::shared_ptr<Collection> empty = factory.CreateCollection("Empty");
   Check(empty->GetTitle() == "Empty", "GetTitle");
   Check(empty->GetNumSongs() == 0, "empty: GetNumSongs 0");
   Check(empty->GetDuration() == 0, "empty: GetDuration 0");
   Check(empty->GetChild(0) == nullptr, "empty: GetChild(0) -> nullptr");
   Check(!empty->Remove("X"), "empty: Remove -> false");

   std::shared_ptr<Collection> c = factory.CreateCollection("C");
   std::shared_ptr<Song> song = factory.CreateSong("Song", "I", 10);
   c->Add(song);
   Check(c->GetNumSongs() == 1 && c->GetDuration() == 10, "add song");
   Check(c->GetChild(0) == song.get(), "GetChild(0) is song");

   c->Add(factory.CreateAlbum("Album", "I", {factory.CreateSong("A1", "I", 20), factory.CreateSong("A2", "I", 30)}));
   Check(c->GetNumSongs() == 3 && c->GetDuration() == 60, "add album");

   std::shared_ptr<Collection> inner = factory.CreateCollection("Inner");
   inner->Add(factory.CreateSong("Deep", "I", 40));
   c->Add(inner);
   Check(c->GetNumSongs() == 4 && c->GetDuration() == 100, "add nested collection");

   c->Add(factory.CreateCollection("EmptyInner"));
   Check(c->GetNumSongs() == 4, "empty nested collection adds no songs");
   Check(c->GetChild(3) != nullptr && c->GetChild(4) == nullptr, "GetChild(size) -> nullptr");
   Check(c->GetChild(-1) == nullptr, "GetChild(-1) -> nullptr");
   Check(c->GetChild(INT_MAX) == nullptr, "GetChild(INT_MAX) -> nullptr");
   Check(c->GetChild(INT_MIN) == nullptr, "GetChild(INT_MIN) -> nullptr");

   std::shared_ptr<Collection> other = factory.CreateCollection("Other");
   bool thrown = false;
   try
   {
      other->Add(song);
      other->Add(inner);
   }
   catch (std::exception const&) { thrown = true; }
   Check(!thrown, "same media in two collections allowed");

   thrown = false;
   try { c->Add(nullptr); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "add nullptr throws");

   thrown = false;
   try { c->Add(c); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "add itself throws");

   thrown = false;
   try { inner->Add(c); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "cycle over one level throws");

   std::shared_ptr<Collection> deeper = factory.CreateCollection("Deeper");
   inner->Add(deeper);
   thrown = false;
   try { deeper->Add(c); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "cycle over two levels throws");

   thrown = false;
   try { factory.CreateCollection(""); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "empty title throws");

   Check(!c->Remove("Missing"), "remove missing -> false");
   Check(c->Remove("Song") && c->GetNumSongs() == 3, "remove top level song");
   Check(c->Remove("Deep") && inner->GetNumSongs() == 0, "remove nested song");
   Check(c->Remove("Album") && c->GetNumSongs() == 0, "remove album");
   Check(!c->Remove("A1"), "song inside album not removable");
   Check(c->Remove("Deeper") && inner->GetChild(0) == nullptr, "remove nested collection");

   std::shared_ptr<Collection> dup = factory.CreateCollection("Dup");
   dup->Add(factory.CreateSong("Same", "I", 1));
   dup->Add(factory.CreateSong("Same", "I", 2));
   Check(dup->Remove("Same") && dup->GetDuration() == 2, "remove only first match");

   std::shared_ptr<Collection> overflow = factory.CreateCollection("Overflow");
   overflow->Add(factory.CreateSong("A", "I", cMax));
   overflow->Add(factory.CreateSong("B", "I", 1));
   thrown = false;
   try { overflow->GetDuration(); }
   catch (std::overflow_error const&) { thrown = true; }
   Check(thrown, "duration overflow throws");
}

static void TestVisitorPlay()
{
   std::cout << "\n--- VisitorPlay ---\n";
   SimpleMediaFactory factory;

   VisitorPlay play1;
   StartCapture();
   factory.CreateSong("Short", "I", 0)->Accept(play1);
   CheckOutput(StopCapture(), "1. Short << 00:00 << I\n", "song 0 s -> 00:00");

   VisitorPlay play2;
   StartCapture();
   factory.CreateSong("Long", "I", 3599)->Accept(play2);
   CheckOutput(StopCapture(), "1. Long << 59:59 << I\n", "song 3599 s -> 59:59");

   VisitorPlay play3;
   StartCapture();
   factory.CreateSong("Hour", "I", 3600)->Accept(play3);
   CheckOutput(StopCapture(), "1. Hour << 60:00 << I\n", "song 3600 s -> 60:00");

   VisitorPlay play4;
   StartCapture();
   factory.CreateCollection("Empty")->Accept(play4);
   CheckOutput(StopCapture(), "Collection: Empty (0 Songs) << 00:00\n", "empty collection");

   VisitorPlay play5;
   StartCapture();
   factory.CreateAlbum("Album", "I", {factory.CreateSong("A", "I", 1)})->Accept(play5);
   CheckOutput(StopCapture(), "Album: Album (1 Songs) << 00:01\n  1. A << 00:01 << I\n", "album");

   std::shared_ptr<Collection> mix = factory.CreateCollection("Mix");
   mix->Add(factory.CreateAlbum("Album", "Band", {factory.CreateSong("A", "I", 61), factory.CreateSong("B", "I", 59)}));
   std::shared_ptr<Collection> inner = factory.CreateCollection("Inner");
   inner->Add(factory.CreateSong("C", "I", 5));
   mix->Add(inner);
   mix->Add(factory.CreateSong("D", "I", 600));

   VisitorPlay play6;
   StartCapture();
   mix->Accept(play6);
   CheckOutput(StopCapture(),
               "Collection: Mix (4 Songs) << 12:05\n"
               "  Album: Album (2 Songs) << 02:00\n"
               "    1. A << 01:01 << I\n"
               "    2. B << 00:59 << I\n"
               "  Collection: Inner (1 Songs) << 00:05\n"
               "    3. C << 00:05 << I\n"
               "  4. D << 10:00 << I\n",
               "nested: indent, numbering, durations");

   StartCapture();
   factory.CreateSong("E", "I", 1)->Accept(play6);
   CheckOutput(StopCapture(), "5. E << 00:01 << I\n", "counter continues on same visitor");
}

static void TestVisitorSearch()
{
   std::cout << "\n--- VisitorSearch ---\n";
   SimpleMediaFactory factory;

   std::shared_ptr<Collection> c = factory.CreateCollection("Rock Classics");
   c->Add(factory.CreateAlbum("Rock Album", "Band", {factory.CreateSong("Rock Song", "I", 1), factory.CreateSong("Ballad", "I", 1)}));
   c->Add(factory.CreateSong("rock lowercase", "I", 1));

   VisitorSearch search1{"Rock"};
   StartCapture();
   c->Accept(search1);
   CheckOutput(StopCapture(), "Rock Classics\nRock Album\nRock Song\n", "finds collection, album, song (case sensitive)");

   VisitorSearch search2{"Ballad"};
   StartCapture();
   c->Accept(search2);
   CheckOutput(StopCapture(), "Ballad\n", "finds song inside album");

   VisitorSearch search3{"Jazz"};
   StartCapture();
   c->Accept(search3);
   CheckOutput(StopCapture(), "", "no match -> no output");

   VisitorSearch search4{"Rock Classics and more"};
   StartCapture();
   c->Accept(search4);
   CheckOutput(StopCapture(), "", "term longer than title -> no output");

   VisitorSearch search5{"Rock Classics"};
   StartCapture();
   c->Accept(search5);
   CheckOutput(StopCapture(), "Rock Classics\n", "exact title match");

   bool thrown = false;
   try { VisitorSearch search{""}; }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "empty search term throws");
}

static void TestMusicPlayer()
{
   std::cout << "\n--- MusicPlayer ---\n";
   SimpleMediaFactory factory;
   MusicPlayer player;

   StartCapture();
   player.Play();
   CheckOutput(StopCapture(), "", "play empty playlist");

   StartCapture();
   player.Search("X");
   CheckOutput(StopCapture(), "search for \"X\": found medias:\n", "search empty playlist");

   Check(!player.Remove("X"), "remove from empty playlist -> false");
   Check(player.GetDuration() == 0, "empty playlist: GetDuration 0");

   bool thrown = false;
   try { player.Add(nullptr); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "add nullptr throws");

   thrown = false;
   try { player.Search(""); }
   catch (std::invalid_argument const&) { thrown = true; }
   Check(thrown, "empty search term throws");

   player.Add(factory.CreateSong("Single", "I", 30));
   StartCapture();
   player.Play();
   CheckOutput(StopCapture(), "1. Single << 00:30 << I\n", "play 1 song");
   Check(player.GetDuration() == 30, "1 song: GetDuration 30");

   std::shared_ptr<Collection> outer = factory.CreateCollection("Outer");
   std::shared_ptr<Collection> inner = factory.CreateCollection("Inner");
   inner->Add(factory.CreateSong("Deep", "I", 5));
   outer->Add(inner);
   player.Add(outer);
   player.Add(factory.CreateAlbum("Album", "Band", {factory.CreateSong("Track", "I", 10)}));

   std::string const expected =
      "1. Single << 00:30 << I\n"
      "Collection: Outer (1 Songs) << 00:05\n"
      "  Collection: Inner (1 Songs) << 00:05\n"
      "    2. Deep << 00:05 << I\n"
      "Album: Album (1 Songs) << 00:10\n"
      "  3. Track << 00:10 << I\n";

   Check(player.GetDuration() == 45, "nested playlist: GetDuration 45");

   StartCapture();
   player.Play();
   CheckOutput(StopCapture(), expected, "play whole playlist");

   StartCapture();
   player.Play();
   CheckOutput(StopCapture(), expected, "numbering restarts on every play");

   StartCapture();
   player.Search("e");
   CheckOutput(StopCapture(), "search for \"e\": found medias:\nSingle\nOuter\nInner\nDeep\n", "search whole playlist");

   Check(!player.Remove("Missing"), "remove missing -> false");
   Check(player.Remove("Deep") && inner->GetNumSongs() == 0, "remove song two levels deep");
   Check(player.GetDuration() == 40, "GetDuration after remove 40");
   Check(player.Remove("Single"), "remove top level song");
   Check(player.Remove("Inner") && outer->GetChild(0) == nullptr, "remove nested collection");
   Check(!player.Remove("Track"), "song inside album not removable");
   Check(player.Remove("Album"), "remove album");
   Check(player.Remove("Outer"), "remove collection");

   StartCapture();
   player.Play();
   CheckOutput(StopCapture(), "", "playlist empty after removing all");
   Check(player.GetDuration() == 0, "GetDuration 0 after removing all");

   MusicPlayer maxPlayer;
   maxPlayer.Add(factory.CreateSong("A", "I", cMax));
   maxPlayer.Add(factory.CreateSong("B", "I", 0));
   Check(maxPlayer.GetDuration() == cMax, "GetDuration exactly max");

   maxPlayer.Add(factory.CreateSong("C", "I", 1));
   thrown = false;
   try { maxPlayer.GetDuration(); }
   catch (std::overflow_error const&) { thrown = true; }
   Check(thrown, "duration overflow throws");
}

static void RunDemo()
{
   std::cout << "\n=== Demo ===\n";
   SimpleMediaFactory factory;
   MusicPlayer player;

   std::shared_ptr<Album> abbey = factory.CreateAlbum("Abbey Road", "The Beatles", {
      factory.CreateSong("Come Together", "The Beatles", 259),
      factory.CreateSong("Something", "The Beatles", 182),
      factory.CreateSong("Here Comes the Sun", "The Beatles", 185)});

   std::shared_ptr<Collection> favourites = factory.CreateCollection("Favourites");
   favourites->Add(factory.CreateSong("Bohemian Rhapsody", "Queen", 354));
   favourites->Add(abbey);

   std::shared_ptr<Collection> chill = factory.CreateCollection("Chill");
   chill->Add(factory.CreateSong("Weightless", "Marconi Union", 480));
   favourites->Add(chill);

   player.Add(favourites);
   player.Add(factory.CreateSong("Imagine", "John Lennon", 183));

   std::cout << "\nPlay:\n";
   player.Play();
   std::cout << "\nTotal duration: " << player.GetDuration() << " s\n";
   std::cout << "\nSearch:\n";
   player.Search("Come");
   std::cout << "\nRemove \"Bohemian Rhapsody\" and \"Chill\", then Play:\n";
   player.Remove("Bohemian Rhapsody");
   player.Remove("Chill");
   player.Play();
   std::cout << "\nTotal duration: " << player.GetDuration() << " s\n";
}

int main()
{
   try
   {
      TestSong();
      TestAlbum();
      TestCollection();
      TestVisitorPlay();
      TestVisitorSearch();
      TestMusicPlayer();

      std::cout << "\n=== Result: " << sPassed << " passed, " << sFailed << " failed ===\n";

      RunDemo();
   }
   catch (std::bad_alloc const& e)
   {
      std::cerr << "Out of memory: " << e.what() << '\n';
      return 1;
   }
   catch (std::exception const& e)
   {
      std::cerr << "Error: " << e.what() << '\n';
      return 1;
   }
   catch (...)
   {
      std::cerr << "Unknown error\n";
      return 1;
   }

   return sFailed == 0 ? 0 : 1;
}
