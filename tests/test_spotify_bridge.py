import unittest
from unittest.mock import Mock

from tools.spotify_bridge import BridgeError, Handler, Spotify


class PlaylistTests(unittest.TestCase):
    uri = "spotify:playlist:0123456789ABCDEFGHIJKL"

    def setUp(self):
        self.spotify = Spotify("test")
        self.spotify.api = Mock()
        self.handler = Mock()
        self.handler.server.spotify = self.spotify
        self.handler.page_query = Handler.page_query

    def get_page(self, page, query="", path="/playlists"):
        self.spotify.api.return_value = page
        Handler.get_route(self.handler, Mock(path=path, query=query))
        status, result = self.handler.respond.call_args[0]
        self.assertEqual(status, 200)
        return result

    def test_default_page(self):
        entry = {"name": "Mix", "uri": self.uri, "images": [{"url": "unused"}]}
        result = self.get_page({"items": [entry], "next": None})
        self.spotify.api.assert_called_once_with("/me/playlists", query={"limit": 10, "offset": 0})
        self.assertEqual(result, {"items": [{"name": "Mix", "uri": self.uri}], "nextOffset": None})

    def test_empty_page(self):
        self.assertEqual(self.get_page({"items": []}), {"items": [], "nextOffset": None})

    def test_skipped_entries_and_utf8_boundary(self):
        entry = {"name": "A" * 126 + "🎵", "uri": self.uri}
        result = self.get_page({"items": [None, {}, entry], "next": "upstream"},
                               "limit=3&offset=6")
        self.assertEqual(result["items"], [{"name": "A" * 126, "uri": self.uri}])
        self.assertEqual(result["nextOffset"], 9)

    def test_invalid_page(self):
        with self.assertRaises(BridgeError) as error:
            self.get_page({"items": None})
        self.assertEqual(error.exception.status, 502)

    tracks_path = "/playlists/0123456789ABCDEFGHIJKL/items"

    def test_tracks_default_page(self):
        track = {"name": "Song", "artists": [{"name": "A"}, {"name": "B"}], "album": {}}
        result = self.get_page({"items": [{"item": track}]}, path=self.tracks_path)
        self.spotify.api.assert_called_once_with(
            self.tracks_path, query={"limit": 10, "offset": 0, "additional_types": "track,episode"})
        self.assertEqual(result, {"items": [{"title": "Song", "artist": "A, B", "position": 0}],
                                  "nextOffset": None})

    def test_track_positions_survive_filtering(self):
        page = {"items": [None, {"item": None}, {"item": {"name": "X", "is_playable": False}},
                          {"item": {"name": "Episode", "type": "episode", "show": {"name": "Show"}}},
                          {"is_local": True, "item": {"name": "Local"}},
                          {"track": {"name": "Song"}}], "next": "upstream"}
        result = self.get_page(page, "offset=12&limit=6", self.tracks_path)
        self.assertEqual(result, {
            "items": [{"title": "Episode", "artist": "Show", "position": 15},
                      {"title": "Song", "artist": "Unknown artist", "position": 17}],
            "nextOffset": 18,
        })

    def test_track_buffers(self):
        track = {"name": "x" * 126 + "🎵", "artists": [{"name": "é" * 70}]}
        result = self.get_page({"items": [{"item": track}]}, path=self.tracks_path)
        self.assertEqual(result["items"][0]["title"], "x" * 126)
        self.assertEqual(result["items"][0]["artist"], "é" * 63)

    def test_empty_and_invalid_track_pages(self):
        self.assertEqual(self.get_page({"items": []}, path=self.tracks_path),
                         {"items": [], "nextOffset": None})
        with self.assertRaises(BridgeError) as error:
            self.get_page({"items": None}, path=self.tracks_path)
        self.assertEqual(error.exception.status, 502)

    def test_podcast_only_page(self):
        page = {"items": [
            {"item": {"type": "episode", "name": "One", "show": {"publisher": "Studio"}}},
            {"item": None, "track": {"type": "episode", "name": "Two"}},
            {"item": {"type": "episode", "name": "Unavailable", "is_playable": False}},
            {"item": {"type": "other", "name": "Unsupported"}},
        ]}
        result = self.get_page(page, path=self.tracks_path)
        self.assertEqual(result["items"], [
            {"title": "One", "artist": "Studio", "position": 0},
            {"title": "Two", "artist": "Podcast", "position": 1},
        ])
