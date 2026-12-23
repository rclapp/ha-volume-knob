"""Run the volume knob blueprint on Home Assistant's automation engine."""

from datetime import timedelta
import hashlib
from pathlib import Path
import shutil

import pytest
from homeassistant.core import SupportsResponse
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import device_registry as dr, entity_registry as er
from homeassistant.setup import async_setup_component
from homeassistant.util import dt as dt_util
from pytest_homeassistant_custom_component.common import (
    MockConfigEntry,
    async_fire_time_changed,
    async_mock_service,
)

BLUEPRINT = Path(__file__).parents[1] / "blueprints/automation/volume_knob.yaml"
KNOB = "knob-device-id"
MY_FAVORITES = [
    {"name": "Jazz", "play": "https://open.spotify.com/playlist/AbC123?si=x"},
    {"name": "Radio", "play": "script.radio"},
    {"name": "Stream", "play": "http://radio.example/stream.mp3"},
    {"name": "No play"},
    "not a favorite",
]
SPOTIFY_PLAYLISTS = [
    {"title": "Road Trip", "media_content_id": "spotify:playlist:rt"},
    {"title": "Jazz copy", "media_content_id": "spotify:playlist:AbC123"},
    {"title": "A very long playlist name that won't fit", "media_content_id": "spotify:playlist:long"},
    {"title": "Pipe | name", "media_content_id": "spotify:album:pipe"},
]
HELPER = "input_text.knob_target"
GROUP = "media_player.outdoors"
TARGETS = [GROUP, "media_player.office", "media_player.kitchen"]


@pytest.fixture
async def calls(hass, request):
    """Set up the blueprint automation, players and mocked actions.

    Parametrize indirectly to pick the now-playing source (default fixed).
    """
    param = getattr(request, "param", "fixed")
    fav_source, spotify_volume = "spotify", True
    if isinstance(param, dict):
        source, ha_url = param.get("source", "fixed"), None
        fav_source = param.get("fav", "spotify")
        spotify_volume = param.get("spotify_volume", True)
    else:
        source, ha_url = param if isinstance(param, tuple) else (param, None)
    dest = Path(hass.config.path("blueprints/automation/test/volume_knob.yaml"))
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy(BLUEPRINT, dest)
    assert await async_setup_component(
        hass, "input_text", {"input_text": {"knob_target": {"max": 255}}}
    )
    hass.states.async_set(
        GROUP,
        "idle",
        {
            "friendly_name": "Outdoors",
            "volume_level": 0.5,
            "speaker_group_members": [
                "media_player.alexa_wiim",
                "media_player.porch",
                "media_player.offline",
                "media_player.no_volume",
            ],
        },
    )
    hass.states.async_set("media_player.alexa_wiim", "idle", {"volume_level": 0.1})
    hass.states.async_set("media_player.wiim", "idle", {"volume_level": 0.3})
    hass.states.async_set("media_player.porch", "idle", {"volume_level": 0.5})
    hass.states.async_set("media_player.offline", "unavailable", {"volume_level": 0.2})
    hass.states.async_set("media_player.no_volume", "idle", {})
    hass.states.async_set("media_player.office", "idle", {"volume_level": 0.99})
    hass.states.async_set("media_player.kitchen", "idle", {"volume_level": 0.31})
    hass.states.async_set(
        "media_player.spotify",
        "playing",
        {
            "media_title": "Song",
            "media_artist": "Artist",
            "entity_picture": "/api/media_player_proxy/media_player.spotify?token=x",
        },
    )
    mocks = {
        name: async_mock_service(hass, domain, service)
        for name, (domain, service) in {
            "play_pause": ("media_player", "media_play_pause"),
            "play": ("media_player", "media_play"),
            "pause": ("media_player", "media_pause"),
            "next": ("media_player", "media_next_track"),
            "previous": ("media_player", "media_previous_track"),
            "status": ("esphome", "volume_knob_show_status"),
            "message": ("esphome", "volume_knob_show_message"),
            "types": ("esphome", "volume_knob_show_speaker_types"),
            "progress": ("esphome", "volume_knob_show_progress"),
            "seek": ("media_player", "media_seek"),
            "join": ("media_player", "join"),
            "favorites": ("esphome", "volume_knob_show_favorites"),
            "play_media": ("media_player", "play_media"),
            "script": ("script", "turn_on"),
            "update": ("homeassistant", "update_entity"),
        }.items()
    }
    mocks["select_source"] = spotify_select_source(hass)
    mocks["browse"] = async_mock_service(
        hass,
        "media_player",
        "browse_media",
        response={"media_player.spotify": {"children": SPOTIFY_PLAYLISTS}},
        supports_response=SupportsResponse.ONLY,
    )
    mocks["volume"] = speaker_volume_set(hass)
    assert await async_setup_component(
        hass,
        "automation",
        {
            "automation": {
                "alias": "Volume knob",
                "use_blueprint": {
                    "path": "test/volume_knob.yaml",
                    "input": {
                        "knob": KNOB,
                        "targets": TARGETS,
                        "current_target": HELPER,
                        "playback": "media_player.spotify",
                        "playback_source": source,
                        "step": 2,
                        "volume_entities": {
                            "media_player.alexa_wiim": "media_player.wiim"
                        },
                        "knob_node": "volume_knob",
                        "favorites_source": fav_source,
                        "spotify_volume": spotify_volume,
                        "favorites": MY_FAVORITES,
                        **({"ha_url": ha_url} if ha_url is not None else {}),
                    },
                }
            }
        },
    )
    await hass.async_block_till_done()
    assert hass.states.get("automation.volume_knob").state == "on"
    yield mocks
    dest.unlink()


def spotify_select_source(hass):
    """Mock media_player.select_source like Spotify: it records the call,
    then reports the new device as its source."""
    recorded = []

    async def select_source(call):
        recorded.append(call)
        for e in call.data["entity_id"]:
            old = hass.states.get(e)
            attrs = dict(old.attributes) if old else {}
            attrs["source"] = call.data["source"]
            hass.states.async_set(e, old.state if old else "idle", attrs)

    hass.services.async_register("media_player", "select_source", select_source)
    return recorded


def speaker_volume_set(hass, delay=0.0):
    """Mock media_player.volume_set like a real speaker: it records the
    call, then reports the new volume (after `delay` seconds)."""
    import asyncio

    recorded = []

    async def volume_set(call):
        recorded.append(call)
        if delay:
            await asyncio.sleep(delay)
        for e in call.data["entity_id"]:
            old = hass.states.get(e)
            attrs = dict(old.attributes) if old else {}
            attrs["volume_level"] = call.data["volume_level"]
            hass.states.async_set(e, old.state if old else "idle", attrs)

    hass.services.async_register("media_player", "volume_set", volume_set)
    return recorded


async def knob(hass, action, device_id=KNOB, **data):
    """Send a knob event the way ESPHome does: values as strings."""
    hass.bus.async_fire(
        "esphome.volume_knob",
        {"device_id": device_id, "action": action, **{k: str(v) for k, v in data.items()}},
    )
    await hass.async_block_till_done()


def volume_calls(calls):
    return sorted(
        (tuple(sorted(c.data["entity_id"])), c.data["volume_level"])
        for c in calls["volume"]
    )


async def test_turn_steps_each_group_speaker(hass, calls):
    """Each available speaker with a volume steps by 3 clicks of 2%."""
    await knob(hass, "rotate", steps=3)
    assert volume_calls(calls) == [
        (("media_player.porch",), 0.56),
        (("media_player.wiim",), 0.36),
    ]


async def test_same_level_speakers_share_one_call(hass, calls):
    hass.states.async_set("media_player.porch", "idle", {"volume_level": 0.3})
    await knob(hass, "rotate", steps=-1)
    assert volume_calls(calls) == [(("media_player.porch", "media_player.wiim"), 0.28)]


async def test_turn_clamps_and_skips_unchanged(hass, calls):
    hass.states.async_set(HELPER, "media_player.office")
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=5)
    assert volume_calls(calls) == [(("media_player.office",), 1.0)]
    calls["volume"].clear()
    assert hass.states.get("media_player.office").attributes["volume_level"] == 1.0
    await knob(hass, "rotate", steps=5)
    assert calls["volume"] == []


async def test_turn_down_to_zero(hass, calls):
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=-40)
    assert volume_calls(calls) == [(("media_player.kitchen",), 0.0)]


async def test_other_device_is_ignored(hass, calls):
    await knob(hass, "rotate", device_id="another-knob", steps=3)
    assert calls["volume"] == []


async def test_press(hass, calls):
    await knob(hass, "press")
    assert calls["play_pause"][0].data["entity_id"] == ["media_player.spotify"]


@pytest.mark.parametrize(
    ("want", "features", "called"),
    [
        ("play", 16384 | 1, "play"),
        ("pause", 16384 | 1, "pause"),
        ("play", 0, "play_pause"),  # no separate play: toggle
        ("pause", 16384, "play_pause"),
        ("", 16384 | 1, "play_pause"),
        ("volume_mute", 16384 | 1, "play_pause"),
    ],
)
async def test_press_says_play_or_pause(hass, calls, want, features, called):
    hass.states.async_set("media_player.spotify", "playing", {"supported_features": features})
    await hass.async_block_till_done()
    await knob(hass, "press", want=want)
    for name in ["play", "pause", "play_pause"]:
        got = [c.data["entity_id"] for c in calls[name]]
        assert got == ([["media_player.spotify"]] if name == called else []), name


async def test_double_press_is_unused(hass, calls):
    """Double press is kept free for a later use: it does nothing yet."""
    await knob(hass, "double_press")
    assert calls["play_pause"] == []
    assert calls["next"] == []


async def test_touch_controls(hass, calls):
    """Tap play/pause, skip back and skip forward reach the playback player."""
    await knob(hass, "play_pause")
    await knob(hass, "previous_track")
    await knob(hass, "next_track")
    for name in ("play_pause", "previous", "next"):
        assert calls[name][0].data["entity_id"] == ["media_player.spotify"]


@pytest.mark.parametrize(
    ("index", "expected"),
    [("2", "media_player.kitchen"), ("0", GROUP), ("3", None), ("-1", None), ("x", None)],
)
async def test_select_target_from_list(hass, calls, index, expected):
    """A list pick chooses by position; a bad position changes nothing."""
    before = hass.states.get(HELPER).state
    await knob(hass, "select_target", index=index)
    assert hass.states.get(HELPER).state == (expected or before)


async def test_long_press_cycles_and_previous_wraps(hass, calls):
    await knob(hass, "long_press")
    assert hass.states.get(HELPER).state == "media_player.office"
    await knob(hass, "next_target")
    await knob(hass, "next_target")
    assert hass.states.get(HELPER).state == GROUP
    await knob(hass, "previous_target")
    assert hass.states.get(HELPER).state == "media_player.kitchen"


async def test_status_sent_to_screen(hass, calls):
    await knob(hass, "long_press")
    status = calls["status"][-1].data
    assert status["target_name"] == "media_player.office"
    assert status["target_index"] == 1
    assert status["target_count"] == 3
    assert status["target_names"] == (
        "Outdoors|media_player.office|media_player.kitchen"
    )
    assert status["volume"] == 99
    assert status["playing"] is True
    assert status["title"] == "Song"
    assert status["artist"] == "Artist"
    assert status["art_path"].startswith("/api/media_player_proxy/")


async def test_group_status_is_average_of_speakers(hass, calls):
    calls["status"].clear()
    await knob(hass, "press")
    status = calls["status"][-1].data
    assert status["target_name"] == "Outdoors"
    assert status["volume"] == 40  # wiim 0.3 and porch 0.5


async def test_unknown_action_only_refreshes(hass, calls):
    await knob(hass, "swipe_up")
    assert calls["volume"] == [] and calls["play_pause"] == []
    assert calls["status"]


async def test_minimal_inputs(hass):
    """Optional inputs left out: no overrides and no screen."""
    dest = Path(hass.config.path("blueprints/automation/test/volume_knob.yaml"))
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy(BLUEPRINT, dest)
    assert await async_setup_component(
        hass, "input_text", {"input_text": {"knob_target": {"max": 255}}}
    )
    hass.states.async_set("media_player.office", "idle", {"volume_level": 0.5})
    hass.states.async_set("media_player.spotify", "paused", {})
    volume = async_mock_service(hass, "media_player", "volume_set")
    assert await async_setup_component(
        hass,
        "automation",
        {
            "automation": {
                "alias": "Volume knob",
                "use_blueprint": {
                    "path": "test/volume_knob.yaml",
                    "input": {
                        "knob": KNOB,
                        "targets": ["media_player.office"],
                        "current_target": HELPER,
                        "playback": "media_player.spotify",
                    },
                },
            }
        },
    )
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=1)
    assert [(c.data["entity_id"], c.data["volume_level"]) for c in volume] == [
        (["media_player.office"], 0.52)
    ]
    await knob(hass, "long_press")
    assert hass.states.get(HELPER).state == "media_player.office"
    dest.unlink()


async def test_slow_speaker_gets_every_turn_from_its_real_volume(hass, calls):
    """An Echo reports its new volume late. Each turn waits for the last to
    be reported, so turns in a row add up instead of reusing a stale volume."""
    import asyncio

    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    calls["status"].clear()
    # Stays at the old volume for 0.3 s after each call, like Amazon's cloud.
    slow = []

    async def slow_volume_set(call):
        slow.append(call.data["volume_level"])
        await asyncio.sleep(0)
        level = call.data["volume_level"]

        async def report():
            await asyncio.sleep(0.3)
            hass.states.async_set("media_player.kitchen", "idle", {"volume_level": level})

        hass.async_create_task(report())

    hass.services.async_register("media_player", "volume_set", slow_volume_set)
    for _ in range(3):
        hass.bus.async_fire(
            "esphome.volume_knob",
            {"device_id": KNOB, "action": "rotate", "steps": "1"},
        )
    await asyncio.sleep(1.5)
    await hass.async_block_till_done()
    assert slow == [0.33, 0.35, 0.37]
    assert hass.states.get("media_player.kitchen").attributes["volume_level"] == 0.37
    # The knob is told the confirmed volume after each turn, never a stale one.
    sent = [c.data["volume"] for c in calls["status"]]
    assert sent and sent[-1] == 37
    assert sent == sorted(sent)


async def test_speaker_that_never_reports_does_not_block(hass, calls):
    """A speaker that never reports its volume holds a turn for at most 2 s."""
    import asyncio
    import time

    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    calls["status"].clear()
    silent = []

    async def silent_volume_set(call):
        silent.append(call.data["volume_level"])

    hass.services.async_register("media_player", "volume_set", silent_volume_set)
    t0 = time.monotonic()
    hass.bus.async_fire(
        "esphome.volume_knob", {"device_id": KNOB, "action": "rotate", "steps": "1"}
    )
    await asyncio.sleep(2.5)
    await hass.async_block_till_done()
    assert silent == [0.33]
    assert calls["status"], "status is still sent after the wait"
    assert time.monotonic() - t0 < 4


@pytest.mark.parametrize("calls", ["auto"], indirect=True)
async def test_auto_source_finds_echo_playing(hass, calls):
    """Whatever is playing: Spotify idle, Amazon Music on a group member."""
    hass.states.async_set("media_player.spotify", "idle", {})
    hass.states.async_set(
        "media_player.porch", "playing",
        {"volume_level": 0.5, "media_title": "Amazon song", "entity_picture": "/p"},
    )
    await hass.async_block_till_done()
    calls["status"].clear()
    await knob(hass, "press")
    assert calls["play_pause"][0].data["entity_id"] == ["media_player.porch"]
    status = calls["status"][-1].data
    assert status["title"] == "Amazon song" and status["playing"] is True


@pytest.mark.parametrize("calls", ["auto"], indirect=True)
async def test_auto_source_prefers_playback_player(hass, calls):
    hass.states.async_set("media_player.kitchen", "playing", {"volume_level": 0.3})
    await hass.async_block_till_done()
    await knob(hass, "next_track")
    assert calls["next"][0].data["entity_id"] == ["media_player.spotify"]


@pytest.mark.parametrize("calls", ["auto"], indirect=True)
async def test_auto_source_nothing_playing_falls_back(hass, calls):
    hass.states.async_set("media_player.spotify", "idle", {})
    await hass.async_block_till_done()
    await knob(hass, "press")
    assert calls["play_pause"][0].data["entity_id"] == ["media_player.spotify"]


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_follow_source_uses_selected_speaker(hass, calls):
    hass.states.async_set("media_player.spotify", "idle", {})
    hass.states.async_set(
        "media_player.kitchen", "paused", {"volume_level": 0.3, "media_title": "Radio"}
    )
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    await knob(hass, "press")
    assert calls["play_pause"][0].data["entity_id"] == ["media_player.kitchen"]
    # A speaker with nothing on falls back to the player above when it plays.
    hass.states.async_set("media_player.spotify", "playing", {"media_title": "Song"})
    hass.states.async_set(HELPER, "media_player.office")
    await hass.async_block_till_done()
    await knob(hass, "next_track")
    assert calls["next"][0].data["entity_id"] == ["media_player.spotify"]


async def test_position_ticks_do_not_refresh(hass, calls):
    """A playing player's position updates don't resend the status."""
    attrs = dict(hass.states.get("media_player.spotify").attributes)
    hass.states.async_set("media_player.spotify", "playing", {**attrs, "media_position": 10})
    await hass.async_block_till_done()
    calls["status"].clear()
    hass.states.async_set("media_player.spotify", "playing", {**attrs, "media_position": 15})
    await hass.async_block_till_done()
    assert calls["status"] == []
    hass.states.async_set(
        "media_player.spotify", "playing", {**attrs, "media_position": 15, "media_title": "Next"}
    )
    await hass.async_block_till_done()
    assert len(calls["status"]) == 1
    assert calls["status"][0].data["title"] == "Next"


async def test_art_path_stays_a_path_by_default(hass, calls):
    """No Home Assistant URL set: the knob adds its own base."""
    await knob(hass, "refresh")
    assert calls["status"][-1].data["art_path"] == (
        "/api/media_player_proxy/media_player.spotify?token=x"
    )


@pytest.mark.parametrize("calls", [("fixed", "http://10.0.0.5:8124/ ")], indirect=True)
async def test_ha_url_makes_full_art_url(hass, calls):
    """A set Home Assistant URL is joined to the path, trailing slash and space trimmed."""
    await knob(hass, "refresh")
    assert calls["status"][-1].data["art_path"] == (
        "http://10.0.0.5:8124/api/media_player_proxy/media_player.spotify?token=x"
    )


@pytest.mark.parametrize("calls", [("fixed", "http://10.0.0.5:8123")], indirect=True)
async def test_ha_url_leaves_full_urls_and_empty_art(hass, calls):
    hass.states.async_set(
        "media_player.spotify", "playing",
        {"media_title": "Song", "entity_picture": "https://i.scdn.co/image/abc"},
    )
    await hass.async_block_till_done()
    await knob(hass, "refresh")
    assert calls["status"][-1].data["art_path"] == "https://i.scdn.co/image/abc"
    hass.states.async_set("media_player.spotify", "playing", {"media_title": "Song"})
    await hass.async_block_till_done()
    await knob(hass, "refresh")
    assert calls["status"][-1].data["art_path"] == ""

async def test_turn_sets_exact_level_from_knob_turn(hass, calls):
    """Knob 0.11 sends the turn's start volume and detents. A single speaker
    gets that exact level even when its reported volume is stale."""
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    # The speaker still reports 0.31, but the turn started at 40% and is
    # 3 detents of 2% in: set 46%.
    await knob(hass, "rotate", steps=1, turn_base=40, turn_total=3)
    assert volume_calls(calls) == [(("media_player.kitchen",), 0.46)]


async def test_exact_level_is_sent_even_if_reported_volume_matches(hass, calls):
    """A stale report can equal the target; set it anyway."""
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=-1, turn_base=33, turn_total=-1)
    assert volume_calls(calls) == [(("media_player.kitchen",), 0.31)]


async def test_exact_level_clamps(hass, calls):
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=5, turn_base=95, turn_total=5)
    assert volume_calls(calls) == [(("media_player.kitchen",), 1.0)]


async def test_group_ignores_turn_base_and_steps_each_speaker(hass, calls):
    """A group keeps its balance: each speaker steps from its own volume."""
    await knob(hass, "rotate", steps=3, turn_base=10, turn_total=3)
    assert volume_calls(calls) == [
        (("media_player.porch",), 0.56),
        (("media_player.wiim",), 0.36),
    ]


async def test_override_speaker_uses_exact_level(hass, calls):
    """An overridden single speaker (Alexa entity -> WiiM) gets the level."""
    hass.states.async_set(
        "media_player.office",
        "idle",
        {"volume_level": 0.5, "speaker_group_members": ["media_player.alexa_wiim"]},
    )
    hass.states.async_set(HELPER, "media_player.office")
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=2, turn_base=30, turn_total=2)
    assert volume_calls(calls) == [(("media_player.wiim",), 0.34)]


async def test_art_prefers_local_copy_of_remote_picture(hass, calls):
    """A player with a remote picture also has entity_picture_local, the
    picture through Home Assistant; send that, the knob can load it."""
    hass.states.async_set(
        "media_player.spotify",
        "playing",
        {
            "media_title": "Song",
            "media_artist": "Artist",
            "entity_picture": "https://i.scdn.co/image/abc",
            "entity_picture_local": "/api/media_player_proxy/media_player.spotify?token=y",
        },
    )
    await hass.async_block_till_done()
    assert calls["status"][-1].data["art_path"] == (
        "/api/media_player_proxy/media_player.spotify?token=y"
    )


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_art_from_spotify_when_speaker_plays_the_same_song(hass, calls):
    """An Alexa speaker playing the Spotify song shows Spotify's picture,
    which loads fast, instead of Home Assistant's slow copy of the remote one."""
    hass.states.async_set(
        "media_player.kitchen",
        "playing",
        {
            "volume_level": 0.31,
            "media_title": "Song",
            "entity_picture": "https://i.scdn.co/image/abc",
            "entity_picture_local": "/api/media_player_proxy/media_player.kitchen?token=k",
        },
    )
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    assert calls["status"][-1].data["art_path"] == (
        "/api/media_player_proxy/media_player.spotify?token=x"
    )


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
@pytest.mark.parametrize(
    ("source", "title", "art"),
    [
        # Spotify plays on this group: its song and picture.
        ("Downstairs", "Song", "/api/media_player_proxy/media_player.spotify?token=x"),
        # Spotify is somewhere else: not its song.
        ("Bedroom", "", ""),
        # A player that doesn't say where it plays: nothing to go by.
        (None, "", ""),
    ],
)
async def test_group_without_song_details_shows_spotifys(hass, calls, source, title, art):
    """An Alexa group can say it plays without a title or picture yet."""
    attrs = {
        "media_title": "Song",
        "media_artist": "Artist",
        "entity_picture": "/api/media_player_proxy/media_player.spotify?token=x",
    }
    if source:
        attrs["source"] = source
    hass.states.async_set("media_player.spotify", "playing", attrs)
    hass.states.async_set(
        "media_player.office",
        "playing",
        {
            "friendly_name": "Downstairs",
            "volume_level": 0.5,
            "speaker_group_members": ["media_player.alexa_wiim"],
        },
    )
    hass.states.async_set(HELPER, "media_player.office")
    await hass.async_block_till_done()
    await knob(hass, "refresh")
    data = calls["status"][-1].data
    assert (data["playing"], data["title"], data["art_path"]) == (True, title, art)


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_art_local_copy_when_songs_differ(hass, calls):
    hass.states.async_set(
        "media_player.kitchen",
        "playing",
        {
            "volume_level": 0.31,
            "media_title": "Other song",
            "entity_picture": "https://i.scdn.co/image/abc",
            "entity_picture_local": "/api/media_player_proxy/media_player.kitchen?token=k",
        },
    )
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    assert calls["status"][-1].data["art_path"] == (
        "/api/media_player_proxy/media_player.kitchen?token=k"
    )


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_follow_ignores_spotify_playing_elsewhere(hass, calls):
    """Spotify plays on another device: an idle selected speaker shows idle,
    not that song."""
    hass.states.async_set(
        "media_player.spotify",
        "playing",
        {"media_title": "Song", "source": "Living Room", "entity_picture": "/p"},
    )
    hass.states.async_set("media_player.kitchen", "idle", {"volume_level": 0.31, "friendly_name": "Kitchen"})
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    status = calls["status"][-1].data
    assert status["title"] == ""
    assert status["playing"] is False
    await knob(hass, "press")
    assert calls["play_pause"][-1].data["entity_id"] == ["media_player.kitchen"]


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_follow_uses_spotify_playing_on_selected_speaker(hass, calls):
    hass.states.async_set(
        "media_player.spotify",
        "playing",
        {"media_title": "Song", "source": "kitchen", "entity_picture": "/p"},
    )
    hass.states.async_set("media_player.kitchen", "idle", {"volume_level": 0.31, "friendly_name": "Kitchen"})
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    assert calls["status"][-1].data["title"] == "Song"


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_follow_group_with_one_member_playing_shows_idle(hass, calls):
    """Music on one member (through its override) isn't shown for the group."""
    hass.states.async_set("media_player.spotify", "playing", {"media_title": "Song", "source": "Porch"})
    hass.states.async_set("media_player.wiim", "playing", {"volume_level": 0.3, "media_title": "Radio"})
    hass.states.async_set(HELPER, GROUP)
    await hass.async_block_till_done()
    status = calls["status"][-1].data
    assert status["title"] == ""
    assert status["playing"] is False


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_follow_group_with_every_member_playing_shows_song(hass, calls):
    """Every available member playing counts as the group playing."""
    for e in ["media_player.wiim", "media_player.porch", "media_player.no_volume"]:
        hass.states.async_set(e, "playing", {"volume_level": 0.3, "media_title": "Radio"})
    hass.states.async_set(HELPER, GROUP)
    await hass.async_block_till_done()
    status = calls["status"][-1].data
    assert status["title"] == "Radio"
    assert status["playing"] is True


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_follow_group_uses_spotify_playing_on_the_group(hass, calls):
    hass.states.async_set("media_player.spotify", "playing", {"media_title": "Song", "source": "Outdoors"})
    hass.states.async_set(HELPER, GROUP)
    await hass.async_block_till_done()
    assert calls["status"][-1].data["title"] == "Song"


# ---- Hold: move the music here (knob 0.12) -------------------------------

SPOTIFY_DEVICES = ["Office", "Outdoors", "Living Room"]
JOIN = 524288


def spotify(hass, state="playing", source="Living Room", devices=SPOTIFY_DEVICES):
    hass.states.async_set(
        "media_player.spotify",
        state,
        {"media_title": "Song", "source": source, "source_list": devices},
    )


async def move_to(hass, calls, target):
    hass.states.async_set(HELPER, target)
    await hass.async_block_till_done()
    calls["message"].clear()
    await knob(hass, "move_here")
    return [c.data["message"] for c in calls["message"]]


async def test_move_spotify_to_selected_speaker(hass, calls):
    hass.states.async_set("media_player.office", "idle", {"volume_level": 0.5, "friendly_name": "office"})
    spotify(hass)
    assert await move_to(hass, calls, "media_player.office") == ["Moved to office"]
    call = calls["select_source"][-1].data
    assert call["entity_id"] == ["media_player.spotify"]
    assert call["source"] == "Office"  # Spotify's own spelling


async def test_move_spotify_to_a_group_by_its_name(hass, calls):
    hass.states.async_set(GROUP, "idle", {**hass.states.get(GROUP).attributes})
    spotify(hass)
    assert await move_to(hass, calls, GROUP) == ["Moved to Outdoors"]
    assert calls["select_source"][-1].data["source"] == "Outdoors"


async def test_move_spotify_already_here(hass, calls):
    hass.states.async_set("media_player.office", "idle", {"volume_level": 0.5, "friendly_name": "Office"})
    spotify(hass, source="office")
    assert await move_to(hass, calls, "media_player.office") == ["Already playing here"]
    assert calls["select_source"] == []


async def test_move_spotify_to_speaker_it_cannot_see(hass, calls):
    hass.states.async_set("media_player.kitchen", "idle", {"volume_level": 0.3, "friendly_name": "Kitchen"})
    spotify(hass)
    assert await move_to(hass, calls, "media_player.kitchen") == ["Kitchen isn't in Spotify"]
    assert calls["select_source"] == []


WIIM_UUID = "uuid:FF970016-0000-1111-2222-3333FF970016"
WIIM_SPOTIFY_ID = hashlib.sha1(b"FF9700160000111122223333").hexdigest()


def wiim_device(hass, entity_id, domain="wiim", identifier=WIIM_UUID):
    """Give an entity a device, as the WiiM integration does."""
    entry = MockConfigEntry(domain=domain)
    entry.add_to_hass(hass)
    device = dr.async_get(hass).async_get_or_create(
        config_entry_id=entry.entry_id, identifiers={(domain, identifier)}
    )
    hass.states.async_remove(entity_id)  # or the registry picks another name
    er.async_get(hass).async_get_or_create(
        "media_player", domain, entity_id, config_entry=entry, device_id=device.id,
        suggested_object_id=entity_id.split(".")[1],
    )


def kitchen_wiim(hass, **kwargs):
    wiim_device(hass, "media_player.kitchen", **kwargs)
    hass.states.async_set("media_player.kitchen", "idle", {"volume_level": 0.3, "friendly_name": "Kitchen"})


@pytest.mark.parametrize(
    "ids", [{}, {"domain": "linkplay", "identifier": "FF970016000011112222" + "3333FF970016"}]
)
async def test_move_spotify_to_wiim_listed_by_its_id(hass, calls, ids):
    kitchen_wiim(hass, **ids)
    spotify(hass, devices=[*SPOTIFY_DEVICES, WIIM_SPOTIFY_ID])
    assert await move_to(hass, calls, "media_player.kitchen") == ["Moved to Kitchen"]
    assert calls["select_source"][-1].data["source"] == WIIM_SPOTIFY_ID
    # Now Spotify plays there, under the ID.
    calls["select_source"].clear()
    assert await move_to(hass, calls, "media_player.kitchen") == ["Already playing here"]
    assert calls["select_source"] == []


@pytest.mark.parametrize("order", [1, -1])
async def test_move_prefers_the_name_over_the_id(hass, calls, order):
    kitchen_wiim(hass)
    spotify(hass, devices=["Kitchen", WIIM_SPOTIFY_ID][::order])
    assert await move_to(hass, calls, "media_player.kitchen") == ["Moved to Kitchen"]
    assert calls["select_source"][-1].data["source"] == "Kitchen"


async def test_another_wiims_id_is_not_this_speaker(hass, calls):
    kitchen_wiim(hass)
    spotify(hass, devices=[*SPOTIFY_DEVICES, "0" * 40])
    assert await move_to(hass, calls, "media_player.kitchen") == ["Kitchen isn't in Spotify"]


async def test_favorite_plays_on_wiim_listed_by_its_id(hass, calls):
    kitchen_wiim(hass)
    spotify(hass, state="idle", devices=[*SPOTIFY_DEVICES, WIIM_SPOTIFY_ID])
    assert await play_favorite(hass, calls, "media_player.kitchen", 0) == ["Playing Jazz"]
    assert calls["select_source"][-1].data["source"] == WIIM_SPOTIFY_ID
    assert calls["play_media"][-1].data["media_content_id"] == "spotify:playlist:AbC123"


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_song_and_volume_from_spotify_on_wiim_by_its_id(hass, calls):
    kitchen_wiim(hass)
    hass.states.async_set(
        "media_player.spotify",
        "playing",
        {"media_title": "Song", "source": WIIM_SPOTIFY_ID, "volume_level": 0.4, "supported_features": 4},
    )
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    status = calls["status"][-1].data
    assert (status["title"], status["volume"]) == ("Song", 40)
    await knob(hass, "rotate", steps=1, turn_base=40, turn_total=1)
    assert volume_calls(calls) == [(("media_player.spotify",), 0.42)]


def kitchen(hass, state="idle", **attrs):
    hass.states.async_set(
        "media_player.kitchen", state, {"volume_level": 0.3, "friendly_name": "Kitchen", **attrs}
    )


async def test_move_a_paused_spotify_song_and_start_it(hass, calls):
    kitchen(hass)
    spotify(hass, state="paused", devices=[*SPOTIFY_DEVICES, "Kitchen"])
    assert await move_to(hass, calls, "media_player.kitchen") == ["Moved to Kitchen"]
    assert calls["select_source"][0].data["source"] == "Kitchen"
    assert calls["play"][0].data["entity_id"] == ["media_player.spotify"]


async def test_move_paused_just_after_the_old_speaker(hass, calls):
    """The old speaker can still say "playing" the same song for a moment."""
    kitchen(hass)
    hass.states.async_set("media_player.office", "playing", {"media_title": "Song"})
    spotify(hass, state="paused", devices=[*SPOTIFY_DEVICES, "Kitchen"])
    assert await move_to(hass, calls, "media_player.kitchen") == ["Moved to Kitchen"]


async def test_move_paused_already_here_starts_it(hass, calls):
    kitchen(hass)
    spotify(hass, state="paused", source="Kitchen")
    assert await move_to(hass, calls, "media_player.kitchen") == ["Moved to Kitchen"]
    assert calls["select_source"] == [] and len(calls["play"]) == 1


async def test_move_paused_spotify_leaves_other_music_alone(hass, calls):
    kitchen(hass)
    hass.states.async_set("media_player.office", "playing", {"media_title": "Radio"})
    spotify(hass, state="paused", devices=[*SPOTIFY_DEVICES, "Kitchen"])
    assert await move_to(hass, calls, "media_player.kitchen") == ["Can't move this music"]
    assert calls["select_source"] == [] and calls["play"] == []


async def test_move_paused_that_never_arrives_doesnt_start_the_old_speaker(hass, calls):
    kitchen(hass)
    spotify(hass, state="paused", devices=[*SPOTIFY_DEVICES, "Kitchen"])
    hass.services.async_remove("media_player", "select_source")
    async_mock_service(hass, "media_player", "select_source")  # Spotify ignores it
    assert await move_to(hass, calls, "media_player.kitchen") == ["Couldn't move to Kitchen"]
    assert calls["play"] == []


async def test_move_nothing_playing(hass, calls):
    spotify(hass, state="idle")
    hass.states.async_set("media_player.kitchen", "idle", {"volume_level": 0.3, "friendly_name": "Kitchen"})
    assert await move_to(hass, calls, "media_player.kitchen") == ["Nothing playing"]
    assert calls["select_source"] == [] and calls["join"] == []


async def test_move_wiim_music_joins_the_selected_wiim(hass, calls):
    """Not Spotify: two speakers that can group are joined."""
    spotify(hass, state="idle")
    hass.states.async_set("media_player.office", "playing", {"volume_level": 0.5, "supported_features": JOIN, "media_title": "Radio"})
    hass.states.async_set("media_player.kitchen", "idle", {"volume_level": 0.3, "supported_features": JOIN, "friendly_name": "Kitchen"})
    assert await move_to(hass, calls, "media_player.kitchen") == ["Now also on Kitchen"]
    call = calls["join"][-1].data
    assert call["entity_id"] == ["media_player.office"]
    assert call["group_members"] == ["media_player.kitchen"]


async def test_move_music_that_cannot_group(hass, calls):
    spotify(hass, state="idle")
    hass.states.async_set("media_player.office", "playing", {"volume_level": 0.5, "media_title": "Amazon"})
    hass.states.async_set("media_player.kitchen", "idle", {"volume_level": 0.3, "friendly_name": "Kitchen"})
    assert await move_to(hass, calls, "media_player.kitchen") == ["Can't move this music"]
    assert calls["join"] == []


async def test_move_non_spotify_already_here(hass, calls):
    spotify(hass, state="idle")
    hass.states.async_set("media_player.kitchen", "playing", {"volume_level": 0.3, "friendly_name": "Kitchen"})
    assert await move_to(hass, calls, "media_player.kitchen") == ["Already playing here"]


async def test_old_knob_long_press_still_changes_speaker(hass, calls):
    hass.states.async_set(HELPER, TARGETS[0])
    await hass.async_block_till_done()
    await knob(hass, "long_press")
    assert hass.states.get(HELPER).state == TARGETS[1]
    assert calls["select_source"] == []


# ---- Favorites (knob 0.12) -----------------------------------------------

FAV_NAMES = "Jazz|Radio|Stream|Road Trip|A very long playlist na...|Pipe / name"


async def favorite_names(hass, calls):
    calls["favorites"].clear()
    await knob(hass, "favorites")
    return [c.data["names"] for c in calls["favorites"]]


async def test_favorites_list_mine_then_spotify(hass, calls):
    """Own list first (bad entries skipped), then Spotify's playlists
    without the one already in the list, names shortened and without |."""
    assert await favorite_names(hass, calls) == [FAV_NAMES]
    browse = calls["browse"][-1].data
    assert browse["entity_id"] == ["media_player.spotify"]
    assert browse["media_content_type"] == "current_user_playlists"


@pytest.mark.parametrize("calls", [{"fav": "list"}], indirect=True)
async def test_favorites_only_my_list(hass, calls):
    assert await favorite_names(hass, calls) == ["Jazz|Radio|Stream"]
    assert calls["browse"] == []


async def test_favorites_when_spotify_lists_nothing(hass, calls):
    """A playback player that isn't Spotify answers with no spotify: links,
    or fails: only your own list."""
    hass.services.async_remove("media_player", "browse_media")
    async_mock_service(
        hass, "media_player", "browse_media",
        response={"media_player.spotify": {"children": [{"title": "Line in", "media_content_id": "line_in"}]}},
        supports_response=SupportsResponse.ONLY,
    )
    assert await favorite_names(hass, calls) == ["Jazz|Radio|Stream"]
    hass.services.async_remove("media_player", "browse_media")
    async_mock_service(
        hass, "media_player", "browse_media",
        supports_response=SupportsResponse.ONLY,
        raise_exception=HomeAssistantError("not supported"),
    )
    assert await favorite_names(hass, calls) == ["Jazz|Radio|Stream"]


async def play_favorite(hass, calls, target, index, **data):
    hass.states.async_set(HELPER, target)
    await hass.async_block_till_done()
    calls["message"].clear()
    await knob(hass, "play_favorite", index=index, **data)
    return [c.data["message"] for c in calls["message"]]


async def test_play_spotify_favorite_moves_spotify_first(hass, calls):
    hass.states.async_set("media_player.office", "idle", {"volume_level": 0.5, "friendly_name": "office"})
    spotify(hass, state="idle")
    assert await play_favorite(hass, calls, "media_player.office", 0) == ["Playing Jazz"]
    assert calls["select_source"][-1].data["source"] == "Office"
    play = calls["play_media"][-1].data
    assert play["entity_id"] == ["media_player.spotify"]
    assert play["media_content_id"] == "spotify:playlist:AbC123"
    assert play["media_content_type"] == "playlist"


async def test_play_spotify_playlist_from_spotify_list(hass, calls):
    hass.states.async_set("media_player.office", "idle", {"volume_level": 0.5, "friendly_name": "Office"})
    spotify(hass, source="Office")
    assert await play_favorite(hass, calls, "media_player.office", 5) == ["Playing Pipe | name"]
    assert calls["select_source"] == []  # already there
    play = calls["play_media"][-1].data
    assert (play["media_content_id"], play["media_content_type"]) == ("spotify:album:pipe", "album")


async def test_play_spotify_favorite_on_speaker_spotify_cannot_see(hass, calls):
    hass.states.async_set("media_player.kitchen", "idle", {"volume_level": 0.3, "friendly_name": "Kitchen"})
    spotify(hass, state="idle")
    assert await play_favorite(hass, calls, "media_player.kitchen", 3) == ["Kitchen isn't in Spotify"]
    assert calls["play_media"] == [] and calls["select_source"] == []


async def test_play_script_favorite(hass, calls):
    assert await play_favorite(hass, calls, GROUP, 1) == ["Playing Radio"]
    call = calls["script"][-1].data
    assert call["entity_id"] == ["script.radio"]
    assert call["variables"]["speaker"] == GROUP
    assert call["variables"]["speakers"] == ["media_player.wiim", "media_player.porch", "media_player.offline", "media_player.no_volume"]


async def test_play_other_media_on_the_speaker(hass, calls):
    assert await play_favorite(hass, calls, "media_player.kitchen", 2) == ["Playing Stream"]
    play = calls["play_media"][-1].data
    assert play["entity_id"] == ["media_player.kitchen"]
    assert play["media_content_id"] == "http://radio.example/stream.mp3"


@pytest.mark.parametrize(("index", "name", "message", "media"), [
    # Spotify reordered its list: the name wins over the row.
    (4, "Pipe / name", "Playing Pipe | name", "spotify:album:pipe"),
    (0, "Pipe / name", "Playing Pipe | name", "spotify:album:pipe"),
    # The row and the name agree.
    (0, "Jazz", "Playing Jazz", "spotify:playlist:AbC123"),
    # Knobs before 0.13 send only the row.
    (0, "", "Playing Jazz", "spotify:playlist:AbC123"),
    # No longer in the list: play nothing rather than something else.
    (0, "Deleted", "Favorite not found", None),
])
async def test_play_favorite_by_name(hass, calls, index, name, message, media):
    hass.states.async_set("media_player.office", "idle", {"volume_level": 0.5, "friendly_name": "Office"})
    spotify(hass, source="Office")
    assert await play_favorite(hass, calls, "media_player.office", index, name=name) == [message]
    assert [c.data["media_content_id"] for c in calls["play_media"]] == ([media] if media else [])


async def test_play_shortened_name(hass, calls):
    hass.states.async_set("media_player.office", "idle", {"volume_level": 0.5, "friendly_name": "Office"})
    spotify(hass, source="Office")
    shown = await play_favorite(hass, calls, "media_player.office", 0, name="A very long playlist na...")
    assert shown[0].startswith("Playing A very long playlist na")
    assert len(calls["play_media"]) == 1


async def test_play_favorite_out_of_range(hass, calls):
    assert await play_favorite(hass, calls, "media_player.kitchen", 40) == ["Favorite not found"]
    assert calls["play_media"] == [] and calls["script"] == []


# ---- Spotify volume: a turn on the speaker Spotify plays on --------------

VOLUME_SET = 4


def spotify_on_office(hass, features=VOLUME_SET):
    hass.states.async_set("media_player.office", "idle", {"volume_level": 0.25, "friendly_name": "Office"})
    hass.states.async_set(
        "media_player.spotify",
        "playing",
        {"media_title": "Song", "source": "office", "volume_level": 0.4, "supported_features": features},
    )
    hass.states.async_set(HELPER, "media_player.office")


async def test_turn_uses_spotify_volume_when_spotify_plays_here(hass, calls):
    spotify_on_office(hass)
    await hass.async_block_till_done()
    assert calls["status"][-1].data["volume"] == 40  # Spotify's, not the Echo's 25
    await knob(hass, "rotate", steps=2, turn_base=40, turn_total=2)
    assert volume_calls(calls) == [(("media_player.spotify",), 0.44)]
    assert calls["update"][-1].data["entity_id"] == ["media_player.spotify"]
    assert calls["status"][-1].data["volume"] == 44


async def test_turn_uses_speaker_when_spotify_plays_elsewhere(hass, calls):
    spotify_on_office(hass)
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=1)
    assert volume_calls(calls) == [(("media_player.kitchen",), 0.33)]
    assert calls["update"] == []


async def test_turn_uses_speaker_when_spotify_cannot_set_volume(hass, calls):
    spotify_on_office(hass, features=0)
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=1)
    assert volume_calls(calls) == [(("media_player.office",), 0.27)]


@pytest.mark.parametrize("calls", [{"spotify_volume": False}], indirect=True)
async def test_spotify_volume_off(hass, calls):
    spotify_on_office(hass)
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=1)
    assert volume_calls(calls) == [(("media_player.office",), 0.27)]


async def test_play_pause_and_skips_refresh_spotify(hass, calls):
    """Spotify is polled every 30 s: after a tap, read it now."""
    for action in ["press", "next_track", "previous_track"]:
        calls["update"].clear()
        await knob(hass, action)
        assert calls["update"][-1].data["entity_id"] == ["media_player.spotify"]


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_play_pause_on_a_speaker_does_not_refresh_it(hass, calls):
    """An Alexa update is slow: only the playback player is refreshed."""
    hass.states.async_set("media_player.spotify", "idle", {})
    hass.states.async_set("media_player.kitchen", "paused", {"volume_level": 0.3, "media_title": "Radio"})
    hass.states.async_set(HELPER, "media_player.kitchen")
    await hass.async_block_till_done()
    await knob(hass, "press")
    assert calls["play_pause"][-1].data["entity_id"] == ["media_player.kitchen"]
    assert calls["update"] == []


async def test_spotify_turn_does_not_wait_for_an_exact_level(hass, calls):
    """An Echo may report a rounded level: the turn must not hang on it."""
    import time

    spotify_on_office(hass)
    hass.services.async_remove("media_player", "volume_set")
    rounded = []

    async def volume_set(call):
        rounded.append(call)
        old = hass.states.get("media_player.spotify")
        hass.states.async_set("media_player.spotify", old.state, {**old.attributes, "volume_level": 0.4})

    hass.services.async_register("media_player", "volume_set", volume_set)
    await hass.async_block_till_done()
    start = time.monotonic()
    await knob(hass, "rotate", steps=1, turn_base=40, turn_total=1)
    assert rounded and time.monotonic() - start < 1.0


# ---- Echos: 30 levels, one per click --------------------------------------

ECHO = {"last_called": False}  # an Alexa Media Player attribute


async def test_echo_click_is_one_echo_level(hass, calls):
    hass.states.async_set("media_player.office", "idle", {**ECHO, "volume_level": 0.3})
    hass.states.async_set(HELPER, "media_player.office")
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=1, turn_base=30, turn_total=1)
    assert volume_calls(calls) == [(("media_player.office",), 0.33)]  # 10 of 30


async def test_echo_turn_snaps_to_echo_levels(hass, calls):
    """A level between the Echo's steps (31%) lands on them."""
    hass.states.async_set("media_player.office", "idle", {**ECHO, "volume_level": 0.31})
    hass.states.async_set(HELPER, "media_player.office")
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=2)
    assert volume_calls(calls) == [(("media_player.office",), 0.37)]  # 9 + 2 = 11 of 30


async def test_echo_turn_stops_at_full_and_zero(hass, calls):
    hass.states.async_set("media_player.office", "idle", {**ECHO, "volume_level": 0.97})
    hass.states.async_set(HELPER, "media_player.office")
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=1, turn_base=97, turn_total=3)
    assert volume_calls(calls) == [(("media_player.office",), 1.0)]
    calls["volume"].clear()
    await knob(hass, "rotate", steps=-1, turn_base=3, turn_total=-5)
    assert volume_calls(calls) == [(("media_player.office",), 0.0)]


async def test_group_with_echo_and_wiim_steps_each_its_own_way(hass, calls):
    """The Echo moves one level per click; the WiiM 2% per click."""
    hass.states.async_set("media_player.porch", "idle", {**ECHO, "volume_level": 0.5})
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=3)
    assert volume_calls(calls) == [
        (("media_player.porch",), 0.6),  # 15 + 3 = 18 of 30
        (("media_player.wiim",), 0.36),
    ]


async def test_spotify_on_an_echo_uses_echo_levels(hass, calls):
    spotify_on_office(hass)
    hass.states.async_set("media_player.office", "idle", {**ECHO, "volume_level": 0.25, "friendly_name": "Office"})
    await hass.async_block_till_done()
    await knob(hass, "rotate", steps=1, turn_base=40, turn_total=1)
    assert volume_calls(calls) == [(("media_player.spotify",), 0.43)]  # 12 + 1 = 13 of 30


def add_speaker(hass, entity_id, domain, model):
    """Give a player the integration and device model it would really have."""
    entry = MockConfigEntry(domain=domain)
    entry.add_to_hass(hass)
    device = dr.async_get(hass).async_get_or_create(
        config_entry_id=entry.entry_id, identifiers={(domain, entity_id)}, model=model
    )
    state = hass.states.get(entity_id)
    hass.states.async_remove(entity_id)
    er.async_get(hass).async_get_or_create(
        "media_player",
        domain,
        entity_id,
        suggested_object_id=entity_id.split(".")[1],
        config_entry=entry,
        device_id=device.id,
    )
    hass.states.async_set(entity_id, state.state, state.attributes)


@pytest.mark.parametrize(
    ("speakers", "expected"),
    [
        (
            [("alexa_media", "Speaker Group"), ("wiim", "WiiM Mini"), ("alexa_media", "Echo Studio")],
            "Alexa group · 4 speakers|WiiM Mini|Alexa · Echo Studio",
        ),
        (
            [("alexa_media", "Stereo/Subwoofer Pair"), ("wiim", None), ("sonos", "Era 100")],
            "Alexa stereo pair|WiiM|Sonos · Era 100",
        ),
        (
            [("other", None), ("linkplay", "Arylic | S50"), ("other", "A model name that is far too long")],
            "Speaker group · 4 speakers|Arylic / S50|A model name that is far to...",
        ),
    ],
)
async def test_speaker_types(hass, calls, speakers, expected):
    """The speaker cards say what each speaker is, in the order of the list."""
    for entity_id, (domain, model) in zip(TARGETS, speakers):
        add_speaker(hass, entity_id, domain, model)
    await knob(hass, "speaker_types")
    assert [c.data["types"] for c in calls["types"]] == [expected]


async def test_speaker_types_without_a_device(hass, calls):
    """Speakers with no integration or model still get a label."""
    await knob(hass, "speaker_types")
    assert calls["types"][0].data["types"] == "Speaker group · 4 speakers|Speaker|Speaker"


async def test_types_are_only_sent_when_asked(hass, calls):
    """An older knob has no such action, so it must never be called for it."""
    await knob(hass, "refresh")
    await knob(hass, "next_target")
    assert calls["types"] == []


# ---- Song position, jumping to a spot, sleep timer (knob 0.13) -----------


def song(hass, entity="media_player.spotify", state="playing", ago=10, **attrs):
    hass.states.async_set(entity, state, {
        "media_title": "Song", "media_duration": 180, "media_position": 60,
        "media_position_updated_at": dt_util.utcnow() - timedelta(seconds=ago),
        "supported_features": 2 | 1 | 4, "volume_level": 0.5, **attrs,
    })


@pytest.mark.parametrize(("state", "attrs", "position", "duration", "can"), [
    ("playing", {}, 70, 180, True),
    ("paused", {}, 60, 180, True),
    ("playing", {"media_position": 175}, 180, 180, True),  # not past the end
    ("playing", {"supported_features": 1}, 70, 180, False),
    ("playing", {"media_duration": None}, 0, 0, False),
    ("playing", {"media_position": None}, 0, 0, False),
    ("playing", {"ago": 900}, 0, 0, False),  # out of date
    ("paused", {"ago": 900}, 60, 180, True),
    ("idle", {}, 0, 0, False),
])
async def test_song_position(hass, calls, state, attrs, position, duration, can):
    song(hass, state=state, **attrs)
    await hass.async_block_till_done()
    calls["status"].clear()
    await knob(hass, "progress")
    data = calls["progress"][-1].data
    assert abs(data["position"] - position) <= 1
    assert (data["duration"], data["can_seek"], data["title"]) == (duration, can, "Song")
    assert calls["status"] == []


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_song_position_from_spotify_playing_on_an_echo(hass, calls):
    """The Echo shows the song but can't jump: Spotify can."""
    song(hass, source="Office")
    song(hass, "media_player.office", friendly_name="Office", media_duration=0, supported_features=1)
    hass.states.async_set(HELPER, "media_player.office")
    await hass.async_block_till_done()
    await knob(hass, "seek", position=90, title="Song")
    assert calls["seek"][0].data == {"entity_id": ["media_player.spotify"], "seek_position": 90}


async def test_seek_while_playing(hass, calls):
    song(hass)
    await knob(hass, "seek", position=90, title="Song")
    assert [c.data["seek_position"] for c in calls["seek"]] == [90]
    assert calls["play"] == [] and calls["message"] == []


async def test_seek_while_paused_starts_the_song(hass, calls):
    song(hass, state="paused")
    await knob(hass, "seek", position=0, title="Song")
    assert len(calls["seek"]) == 1 and len(calls["play"]) == 1


@pytest.mark.parametrize(("attrs", "data", "message"), [
    ({}, {"position": 90, "title": "Last song"}, "The song changed"),
    ({"supported_features": 1}, {"position": 90, "title": "Song"}, "Can't jump in this song"),
    ({}, {"position": 200, "title": "Song"}, "Can't jump in this song"),
    ({}, {"title": "Song"}, "Can't jump in this song"),
])
async def test_seek_refused(hass, calls, attrs, data, message):
    song(hass, **attrs)
    await knob(hass, "seek", **data)
    assert calls["seek"] == []
    assert calls["message"][-1].data["message"] == message


def pausing(hass):
    """media_pause that really pauses, noting the volume at that moment."""
    at = []

    async def pause(call):
        for e in call.data["entity_id"]:
            old = hass.states.get(e)
            at.append(old.attributes.get("volume_level"))
            hass.states.async_set(e, "paused", old.attributes)

    hass.services.async_register("media_player", "media_pause", pause)
    return at


async def test_sleep_timer_fades_stops_and_restores(hass, calls):
    song(hass, "media_player.kitchen", volume_level=0.4)
    song(hass)
    at = pausing(hass)
    # Set on the kitchen (2); the group is selected now.
    hass.states.async_set(HELPER, GROUP)
    await hass.async_block_till_done()
    calls["volume"].clear()
    await fire_and_run(hass, "sleep_stop", index=2)
    levels = [c.data["volume_level"] for c in calls["volume"]]
    assert {tuple(c.data["entity_id"]) for c in calls["volume"]} == {("media_player.kitchen",)}
    assert levels == sorted(levels[:8], reverse=True) + [0.4]
    assert levels[7] == 0.08 and len(at) == 1
    assert hass.states.get("media_player.kitchen").attributes["volume_level"] == 0.4
    assert calls["message"][-1].data["message"] == "Good night"


async def test_sleep_timer_cancelled_by_a_touch(hass, calls):
    song(hass, "media_player.kitchen", volume_level=0.4)
    song(hass)
    at = pausing(hass)
    await fire_and_run(hass, "sleep_stop", index=2, cancel_after=3)
    assert at == []
    assert 3 <= len(calls["volume"]) <= 5
    assert hass.states.get("media_player.kitchen").attributes["volume_level"] == 0.4
    assert calls["message"][-1].data["message"] == "Music stays on"


async def test_sleep_cancel_starts_no_run_of_its_own(hass, calls):
    """The knob repeats it until it is heard; that must not fill the queue."""
    song(hass)
    await hass.async_block_till_done()
    before = len(calls["status"])
    for _ in range(8):
        await knob(hass, "sleep_cancel")
    assert len(calls["status"]) == before
    await knob(hass, "refresh")
    assert len(calls["status"]) == before + 1


async def test_sleep_timer_with_nothing_playing(hass, calls):
    song(hass, state="paused")
    await knob(hass, "sleep_stop", index=2)
    assert calls["volume"] == [] and calls["pause"] == []


async def fire_and_run(hass, action, cancel_after=None, **data):
    """Fire a knob event and pass the time until its run has ended."""
    import asyncio

    hass.bus.async_fire("esphome.volume_knob",
                        {"device_id": KNOB, "action": action, **{k: str(v) for k, v in data.items()}})
    at = dt_util.utcnow()
    for i in range(24):
        for _ in range(12):
            await asyncio.sleep(0)
        if cancel_after == i:
            hass.bus.async_fire("esphome.volume_knob", {"device_id": KNOB, "action": "sleep_cancel"})
            cancel_after = None
        else:
            at += timedelta(seconds=2.6)
            async_fire_time_changed(hass, at)
        await asyncio.sleep(0.01)
    await hass.async_block_till_done()


# ---- Speakers that say "playing" after the music has left ----------------


def echo(hass, entity, title, state="playing", **attrs):
    hass.states.async_set(entity, state, {
        "friendly_name": entity.split(".")[1].title(), "media_title": title, "volume_level": 0.3,
        "entity_picture": "https://i.scdn.co/image/x", **attrs,
    })


async def shown_on(hass, calls, target):
    hass.states.async_set(HELPER, "media_player.other")
    hass.states.async_set(HELPER, target)
    await hass.async_block_till_done()
    return calls["status"][-1].data


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
@pytest.mark.parametrize("state", ["playing", "paused"])
async def test_echo_still_claiming_spotifys_song_is_idle(hass, calls, state):
    echo(hass, "media_player.office", "Song")
    echo(hass, "media_player.kitchen", "Song")
    spotify(hass, state=state, source="Kitchen")
    data = await shown_on(hass, calls, "media_player.office")
    assert (data["playing"], data["title"], data["art_path"]) == (False, "", "")
    data = await shown_on(hass, calls, "media_player.kitchen")
    assert (data["playing"], data["title"]) == (True, "Song")


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_song_left_behind_when_spotify_moved(hass, calls, freezer):
    """The Echo keeps the last song it played; Spotify has gone on to others."""
    echo(hass, "media_player.office", "Last song")
    freezer.tick(60)
    echo(hass, "media_player.kitchen", "Song")
    spotify(hass, source="Kitchen")
    freezer.tick(5)
    data = await shown_on(hass, calls, "media_player.office")
    assert (data["playing"], data["title"], data["art_path"]) == (False, "", "")


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_someone_elses_spotify_is_shown_until_it_stops_changing(hass, calls, freezer):
    echo(hass, "media_player.kitchen", "Song")
    spotify(hass, source="Kitchen")
    freezer.tick(90)
    echo(hass, "media_player.office", "Their song")
    assert (await shown_on(hass, calls, "media_player.office"))["title"] == "Their song"
    freezer.tick(500)
    assert (await shown_on(hass, calls, "media_player.office"))["title"] == ""


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
@pytest.mark.parametrize(("source", "attrs"), [
    ("Office", {}),  # Spotify is right here
    ("Everywhere", {}),  # on something the knob doesn't know: it may be here
])
async def test_real_song_is_kept(hass, calls, source, attrs):
    echo(hass, "media_player.office", "Song", **attrs)
    spotify(hass, source=source)
    assert (await shown_on(hass, calls, "media_player.office"))["title"] == "Song"


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_other_music_is_kept_while_spotify_plays_elsewhere(hass, calls, freezer):
    echo(hass, "media_player.office", "Radio", entity_picture="https://example/x")
    echo(hass, "media_player.kitchen", "Song")
    spotify(hass, source="Kitchen")
    freezer.tick(3600)
    assert (await shown_on(hass, calls, "media_player.office"))["title"] == "Radio"


async def test_move_asks_spotify_until_it_is_there(hass, calls):
    """Spotify's first answers can still name the old speaker."""
    kitchen(hass)
    spotify(hass, devices=[*SPOTIFY_DEVICES, "Kitchen"])
    async_mock_service(hass, "media_player", "select_source")
    asked = []

    async def update(call):
        asked.append(call)
        if len(asked) == 2:
            spotify(hass, source="Kitchen")

    hass.services.async_register("homeassistant", "update_entity", update)
    assert await move_to(hass, calls, "media_player.kitchen") == ["Moved to Kitchen"]
    assert len(asked) == 2


async def test_move_spotify_never_confirms(hass, calls):
    kitchen(hass)
    spotify(hass, devices=[*SPOTIFY_DEVICES, "Kitchen"])
    async_mock_service(hass, "media_player", "select_source")
    assert await move_to(hass, calls, "media_player.kitchen") == ["Kitchen hasn't answered yet"]


async def test_choosing_a_speaker_asks_spotify_where_it_is(hass, calls):
    spotify(hass)
    await hass.async_block_till_done()
    calls["update"].clear()
    await knob(hass, "select_target", index=1)
    assert [c.data["entity_id"] for c in calls["update"]] == [["media_player.spotify"]]


MEMBERS = ["media_player.kitchen", "media_player.office"]


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
@pytest.mark.parametrize(("kitchen_state", "office_state", "title"), [
    ("playing", "paused", ""),  # music on one, a leftover on the other
    ("paused", "paused", "Old song"),
    ("playing", "playing", "Old song"),
    ("paused", "idle", ""),
])
async def test_group_song_needs_all_members_alike(hass, calls, kitchen_state, office_state, title):
    echo(hass, "media_player.kitchen", "Old song", kitchen_state)
    echo(hass, "media_player.office", "Old song", office_state)
    spotify(hass, source="Somewhere else")
    alexa = hass.states.get(GROUP)
    hass.states.async_set(GROUP, "idle", {**alexa.attributes, "speaker_group_members": MEMBERS})
    assert (await shown_on(hass, calls, GROUP))["title"] == title


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_group_with_a_left_over_song_is_not_playing(hass, calls):
    """Spotify plays on one member only; the other still claims its song."""
    echo(hass, "media_player.kitchen", "Song")
    echo(hass, "media_player.office", "Song")
    spotify(hass, source="Kitchen")
    alexa = hass.states.get(GROUP)
    hass.states.async_set(GROUP, "idle", {**alexa.attributes, "speaker_group_members": MEMBERS})
    data = await shown_on(hass, calls, GROUP)
    assert (data["playing"], data["title"]) == (False, "")


LONG = "I'll Be Home For Christmas (If Only In My Dreams) - Remastered 1999"


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
@pytest.mark.parametrize(("speaker_title", "duration"), [
    (LONG[:63], 180),  # as a WiiM sends it
    (LONG, 180),
    ("Another song altogether, with a title that is just as long", 0),
    ("I'll Be Home", 0),  # too short to have been cut off
])
async def test_song_with_a_cut_off_title(hass, calls, speaker_title, duration):
    """The speaker's own position is old; Spotify's counts if it's the same song."""
    song(hass, "media_player.kitchen", media_title=speaker_title, ago=1500, friendly_name="Kitchen")
    song(hass, media_title=LONG, source="Kitchen", entity_picture="/spotify.jpg")
    data = await shown_on(hass, calls, "media_player.kitchen")
    assert (data["art_path"] == "/spotify.jpg") == (duration > 0)
    await knob(hass, "progress")
    data = calls["progress"][-1].data
    assert (data["title"], data["duration"]) == (speaker_title.strip(), duration)


async def test_move_paused_with_a_cut_off_title(hass, calls):
    """The old speaker says "playing" a moment longer, with a shorter title."""
    kitchen(hass)
    hass.states.async_set("media_player.office", "playing", {"media_title": LONG[:63]})
    spotify(hass, state="paused", devices=[*SPOTIFY_DEVICES, "Kitchen"])
    old = hass.states.get("media_player.spotify")
    hass.states.async_set("media_player.spotify", "paused", {**old.attributes, "media_title": LONG})
    await move_to(hass, calls, "media_player.kitchen")
    assert calls["select_source"]


async def test_move_is_tried_again_when_spotify_refuses(hass, calls):
    """An Echo that sleeps: "Resource not found", and a moment later it works."""
    kitchen(hass)
    spotify(hass, devices=[*SPOTIFY_DEVICES, "Kitchen"])
    tries = []

    async def select(call):
        tries.append(call.data["source"])
        if len(tries) == 1:
            raise HomeAssistantError("Resource not found: v1/me/player")
        spotify(hass, source="Kitchen")

    hass.services.async_register("media_player", "select_source", select)
    assert await move_to(hass, calls, "media_player.kitchen") == ["Moved to Kitchen"]
    assert tries == ["Kitchen", "Kitchen"]


@pytest.mark.parametrize(("source", "state", "asks"), [
    ("Kitchen", "paused", 1),  # paused from a phone
    ("Kitchen", "idle", 1),  # the music has moved on
    ("Living Room", "paused", 0),  # not Spotify's speaker
])
async def test_speaker_that_stops_asks_spotify_at_once(hass, calls, source, state, asks):
    echo(hass, "media_player.kitchen", "Song")
    spotify(hass, source=source)
    await hass.async_block_till_done()
    calls["update"].clear()
    echo(hass, "media_player.kitchen", "Song", state)
    await hass.async_block_till_done()
    assert len(calls["update"]) == asks


async def test_volume_change_on_spotifys_speaker_asks_nothing(hass, calls):
    echo(hass, "media_player.kitchen", "Song")
    spotify(hass, source="Kitchen")
    await hass.async_block_till_done()
    calls["update"].clear()
    echo(hass, "media_player.kitchen", "Song", volume_level=0.6)
    await hass.async_block_till_done()
    assert not calls["update"]


@pytest.mark.parametrize("calls", ["follow"], indirect=True)
async def test_pause_keeps_the_same_picture(hass, calls):
    """A WiiM's link to the cover differs from Spotify's."""
    art = []
    for state in ("playing", "paused"):
        song(hass, "media_player.kitchen", state=state, friendly_name="Kitchen", entity_picture="/wiim.jpg")
        song(hass, state=state, source="Kitchen", entity_picture="/spotify.jpg")
        art.append((await shown_on(hass, calls, "media_player.kitchen"))["art_path"])
    assert art == ["/spotify.jpg", "/spotify.jpg"]
