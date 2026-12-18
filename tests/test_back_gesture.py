#!/usr/bin/python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Unit tests for the pure parts of src/back-gesture (haptics maths, springs, Android's state machine).
# GTK, evdev, cairo and GLib are replaced by stubs, so no display, no uinput and no phone are needed.
import importlib.machinery
import importlib.util
import os
import sys
import types
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
os.environ['BACK_GESTURE_HAPTICS_CAL'] = '/nonexistent/haptics.cal'	# use the built-in calibration defaults
for name in ('evdev', 'evdev.ecodes', 'gi', 'gi.repository', 'cairo'):
	sys.modules[name] = mock.MagicMock()
sys.modules['evdev'].ecodes = sys.modules['evdev.ecodes']
loader = importlib.machinery.SourceFileLoader('back_gesture', os.path.join(HERE, '..', 'src', 'back-gesture'))
spec = importlib.util.spec_from_loader('back_gesture', loader)
bg = importlib.util.module_from_spec(spec)
loader.exec_module(bg)


class Clock:
	now = 100.0

	def monotonic(self):
		return self.now


class FakePanel:
	set_targets = bg.Panel.set_targets

	def __init__(self):
		self.springs = {k: bg.Spring(0.0) for k in bg.Panel.QUANTITIES}
		self.shown = 0
		self.hidden_later = []

	def show(self, y, height):
		self.shown += 1

	def hide_later(self, ms):
		self.hidden_later.append(ms)


class Haptics(unittest.TestCase):
	def test_rounding_half_away_from_zero(self):
		self.assertEqual(bg.round_half_away(2.5), 3)
		self.assertEqual(bg.round_half_away(-2.5), -3)
		self.assertEqual(bg.round_half_away(2.4), 2)

	def test_default_ticks(self):
		# Pinned values of the Pixel 6 defaults (v_click 5..95, v_tick 5..100)
		self.assertEqual(bg.TICK, (2, bg.amplitude_scale(bg.vol_level(bg.f32(bg.f32(0.7) * bg.f32(0.5)), (5, 95)))))
		self.assertEqual(bg.TICK_BACK, (9, bg.amplitude_scale(bg.vol_level(bg.f32(0.4), (5, 100)))))
		self.assertEqual(bg.vol_level(0.0, (5, 95)), 5)
		self.assertEqual(bg.vol_level(1.0, (5, 95)), 95)
		self.assertEqual(bg.amplitude_scale(100), 0)


class Springs(unittest.TestCase):
	def test_converges(self):
		s = bg.Spring(0.0)
		s.set(10.0, (800, .76))
		for _ in range(2000):
			if not s.step(1 / 90):
				break
		self.assertEqual(s.x, 10.0)

	def test_immediate(self):
		s = bg.Spring(0.0)
		s.set(3.0, immediate=True)
		self.assertEqual((s.x, s.v), (3.0, 0.0))


class StateMachine(unittest.TestCase):
	def setUp(self):
		self.clock = Clock()
		self.patches = [mock.patch.object(bg, 'time', self.clock), mock.patch.object(bg, 'vibrate'),
				mock.patch.object(bg, 'send_back'), mock.patch.object(bg.GLib, 'timeout_add')]
		self.time, self.vibrate, self.send_back, _ = [p.start() for p in self.patches]
		self.g = bg.Gesture(mock.MagicMock())
		self.g.panels = {True: FakePanel(), False: FakePanel()}

	def tearDown(self):
		mock.patch.stopall()

	def swipe_to_active(self, left=True):
		self.g.down(left, 5 if left else 1075, 1000, detected=True)
		sign = 1 if left else -1
		self.g.moved(self.g.x0 + sign * 40, 1000)
		self.assertEqual(self.g.state, 'entry')
		self.g.moved(self.g.x0 + sign * 100, 1000)
		self.assertEqual(self.g.state, 'active')

	def test_commit_from_left(self):
		self.swipe_to_active(True)
		self.vibrate.assert_called_once_with(bg.TICK)
		self.g.up()
		self.send_back.assert_called_once_with()
		self.assertEqual(self.g.state, 'gone')
		self.assertEqual(self.g.panel.hidden_later, [350])

	def test_commit_from_right(self):
		self.swipe_to_active(False)
		self.g.up()
		self.send_back.assert_called_once_with()

	def test_short_swipe_cancels(self):
		self.g.down(True, 5, 1000, detected=True)
		self.g.moved(45, 1000)
		self.g.up()
		self.send_back.assert_not_called()
		self.assertEqual(self.g.panel.hidden_later, [350])

	def test_vertical_swipe_never_activates(self):
		self.g.down(True, 5, 1000, detected=True)
		self.g.moved(45, 1000)
		self.g.moved(100, 1400)
		self.assertEqual(self.g.state, 'entry')
		self.g.up()
		self.send_back.assert_not_called()

	def test_pull_back_deactivates_and_reactivates(self):
		self.swipe_to_active()
		self.clock.now += 0.5
		self.g.moved(self.g.x0 + 100 - 100, 1000)
		self.assertEqual(self.g.state, 'inactive')
		self.vibrate.assert_called_with(bg.TICK_BACK)
		self.g.up()
		self.send_back.assert_not_called()

	def test_reactivation(self):
		self.swipe_to_active()
		self.clock.now += 0.5
		self.g.moved(self.g.x0 + 100 - 100, 1000)
		self.g.moved(self.g.x0 + 100 + 10, 1000)
		self.assertEqual(self.g.state, 'active')
		self.assertEqual(self.vibrate.call_count, 3)

	def test_no_deactivation_within_minimum_time(self):
		self.swipe_to_active()
		self.g.moved(self.g.x0 + 100 - 100, 1000)
		self.assertEqual(self.g.state, 'active')

	def test_long_press_gives_up_without_plugin(self):
		self.g.down(True, 5, 1000, detected=False)
		self.clock.now += bg.LONG_PRESS + 0.01
		self.g.moved(100, 1000)
		self.assertEqual(self.g.state, 'off')

	def test_long_press_ignored_when_plugin_detected(self):
		self.g.down(True, 5, 1000, detected=True)
		self.clock.now += 1
		self.g.moved(50, 1000)
		self.assertEqual(self.g.state, 'entry')

	def test_swipe_towards_edge_gives_up(self):
		self.g.down(False, 1075, 1000, detected=True)
		self.g.moved(1076, 1000)
		self.g.moved(1079, 1000)
		self.assertIn(self.g.state, ('waiting', 'off'))
		self.g.up()
		self.send_back.assert_not_called()

	def test_cancel(self):
		self.swipe_to_active()
		self.g.cancel()
		self.assertEqual(self.g.state, 'gone')
		self.send_back.assert_not_called()


if __name__ == '__main__':
	unittest.main()
