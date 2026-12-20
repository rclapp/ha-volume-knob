"""Run the volume knob blueprint on Home Assistant's automation engine."""

from pathlib import Path
import shutil

import pytest
from homeassistant.setup import async_setup_component
from pytest_homeassistant_custom_component.common import async_mock_service

BLUEPRINT = Path(__file__).parents[1] / "blueprints/automation/volume_knob.yaml"
KNOB = "knob-device-id"
HELPER = "input_text.knob_target"
GROUP = "media_player.outdoors"
TARGETS = [GROUP, "media_player.office", "media_player.kitchen"]


@pytest.fixture
async def calls(hass, request):
    """Set up the blueprint automation, players and mocked actions.

    Parametrize indirectly to pick the now-playing source (default fixed).
    """
    param = getattr(request, "param", "fixed")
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
            "volume": ("media_player", "volume_set"),
            "play_pause": ("media_player", "media_play_pause"),
            "next": ("media_player", "media_next_track"),
            "previous": ("media_player", "media_previous_track"),
            "status": ("esphome", "volume_knob_show_status"),
        }.items()
    }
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
    hass.states.async_set("media_player.office", "idle", {"volume_level": 1.0})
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


async def test_fast_spin_does_not_pile_up(hass, calls):
    """Turns that arrive while speakers are slow are dropped, not replayed."""
    import asyncio

    release = asyncio.Event()
    started = []

    async def slow_volume_set(call):
        started.append(call.data["volume_level"])
        await release.wait()

    hass.services.async_register("media_player", "volume_set", slow_volume_set)
    for _ in range(6):
        hass.bus.async_fire(
            "esphome.volume_knob",
            {"device_id": KNOB, "action": "rotate", "steps": "1"},
        )
    await asyncio.sleep(0.05)
    release.set()
    await hass.async_block_till_done()
    # One turn runs and one waits; the other four are dropped. Each run sets
    # the group's two speakers, and the mock leaves their volumes unchanged.
    assert started == [0.32, 0.52, 0.32, 0.52]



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
