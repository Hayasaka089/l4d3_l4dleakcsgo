"""Offline tests: no game executable or game process is used."""
import socket
import subprocess
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

import probe_terror_gameplay as probe


class ProbeTests(unittest.TestCase):
    def test_reservations_are_distinct_and_bound(self):
        ports, held = probe.reserve_ports()
        try:
            self.assertEqual(len(set(ports)), 3)
            for port in ports:
                for kind in (socket.SOCK_STREAM, socket.SOCK_DGRAM):
                    with socket.socket(socket.AF_INET, kind) as sock:
                        with self.assertRaises(OSError):
                            sock.bind(('0.0.0.0', port))
        finally:
            for sock in held:
                sock.close()

    def test_listener_ownership_and_process_exit(self):
        proc = Mock(pid=123)
        proc.poll.return_value = None
        rows = ('TCP  0.0.0.0:32100  0.0.0.0:0  LISTENING  123\n'
                'TCP  127.0.0.1:32100  127.0.0.1:32101  ESTABLISHED  999\n'
                'TCP  0.0.0.0:32102  0.0.0.0:0  LISTENING  999\n')
        with patch.object(subprocess, 'check_output', return_value=rows):
            probe.require_owned_listener(proc, 32100)
            with self.assertRaisesRegex(RuntimeError, 'ownership mismatch'):
                probe.require_owned_listener(proc, 32102)
            with self.assertRaisesRegex(RuntimeError, 'ownership mismatch'):
                probe.require_owned_listener(proc, 32103)
            proc.poll.return_value = 0
            with self.assertRaisesRegex(RuntimeError, 'exited'):
                probe.require_owned_listener(proc, 32100)

    def test_direct_and_queue_are_independent(self):
        game = Path.cwd() / 'left4dead3'
        header = f'PARITY_IO_GAME_DIR {game}\nPARITY_IO_SAMPLE initial false\n'
        direct = 'PARITY_IO_DIRECT_ACCEPTED 1\nPARITY_IO_SAMPLE direct true\n'
        good = probe.classify_input_io(header + direct + 'PARITY_IO_SAMPLE queued false\n', game)
        self.assertTrue(good['game_dir_verified'])
        self.assertTrue(good['direct_input'])
        self.assertTrue(good['queued_input'])
        crlf = probe.classify_input_io((header + direct + 'PARITY_IO_SAMPLE queued false\n').replace('\n', '\r\n'), game)
        self.assertEqual(crlf, good)
        stalled = probe.classify_input_io(header + direct + 'PARITY_IO_SAMPLE queued true\n', game)
        self.assertTrue(stalled['direct_input'])
        self.assertFalse(stalled['queued_input'])
        rejected = probe.classify_input_io(header + 'PARITY_IO_DIRECT_ACCEPTED 0\nPARITY_IO_SAMPLE direct false\nPARITY_IO_SAMPLE queued false\n', game)
        self.assertFalse(rejected['direct_input'])
        self.assertFalse(rejected['queued_input'])
        self.assertFalse(probe.classify_input_io(header + direct, game.parent)['game_dir_verified'])

    @staticmethod
    def panic_state(label, stage, pending, live, waves=1, total=1, limit=30,
                    enabled=1):
        state = (f'PARITY_PANIC_STATE {label} enabled={enabled} stage={stage} '
                 f'waves={waves} total={total} pending={pending} live={live} limit={limit}')
        return state + '\n'

    def test_panic_natural_complete(self):
        state = self.panic_state
        data = (state('baseline', 4, 0, 5, waves=0, total=0)
                + state('natural_0', 0, 0, 5, waves=0)
                + state('natural_1', 2, 50, 5)
                + state('natural_2', 2, 25, 30)
                + state('natural_3', 2, 0, 29)
                + state('natural_4', 4, 0, 29))
        result = probe.classify_panic(data)
        self.assertTrue(result['panic_processed'])
        self.assertTrue(result['panic_natural_materialized'])
        self.assertTrue(result['panic_natural_completed'])
        self.assertEqual(result, probe.classify_panic(data.replace('\n', '\r\n')))

    def test_panic_assisted_drain_keeps_cap_and_real_completion(self):
        state = self.panic_state
        data = (state('baseline', 4, 0, 30, waves=0, total=0)
                + state('natural_0', 2, 50, 30)
                + state('natural_1', 2, 42, 30)
                + 'PARITY_PANIC_CONTROL drain_2\n'
                + state('drain_2', 2, 23, 19)
                + state('drain_3', 2, 0, 23)
                + state('drain_4', 4, 0, 23))
        result = probe.classify_panic(data)
        self.assertTrue(result['panic_processed'])
        self.assertTrue(result['panic_cap_respected'])
        self.assertTrue(result['panic_materialized'])
        self.assertTrue(result['panic_natural_materialized'])
        self.assertFalse(result['panic_natural_completed'])
        self.assertEqual(result['panic_controls'], ['drain_2'])
        self.assertEqual(result, probe.classify_panic(data.replace('PARITY_PANIC_CONTROL drain_2\n', 'PARITY_PANIC_CONTROL drain_2 \t\r\n')))
        self.assertFalse(probe.classify_panic(data.replace('PARITY_PANIC_CONTROL drain_2\n', ''))['panic_processed'])

    def test_panic_callback_distinguishes_completion_then_reset(self):
        state = self.panic_state
        prefix = (state('baseline', 4, 0, 5, waves=0, total=0)
                  + state('natural_0', 2, 50, 5)
                  + state('natural_1', 2, 25, 30)
                  + state('natural_2', 2, 0, 30))
        done = state('natural_3', 4, 0, 30, waves=0, total=0)
        self.assertTrue(probe.classify_panic(prefix + 'PARITY_PANIC_FINISHED\n' + done)['panic_processed'])
        self.assertFalse(probe.classify_panic(prefix + done)['panic_processed'])
        self.assertFalse(probe.classify_panic('PARITY_PANIC_FINISHED\n' + prefix + done)['panic_processed'])
        self.assertFalse(probe.classify_panic(prefix + 'PARITY_PANIC_FINISHED\nPARITY_PANIC_FINISHED\n' + done)['panic_processed'])

    def test_panic_partial_queue_drop_is_not_completion(self):
        state = self.panic_state
        data = (state('baseline', 4, 0, 26, waves=0, total=0)
                + state('natural_0', 2, 42, 30)
                + state('natural_1', 2, 36, 30)
                + state('natural_2', 2, 29, 30))
        result = probe.classify_panic(data)
        self.assertTrue(result['panic_admitted'])
        self.assertFalse(result['panic_drained'])
        self.assertFalse(result['panic_completed'])
        self.assertFalse(result['panic_processed'])
        self.assertFalse(probe.classify_panic(
            'PARITY_PANIC 0 pending=42 live=30\nPARITY_PANIC 1 pending=29 live=30\n')['panic_processed'])

    def test_panic_rejects_reset_or_disabled_or_zero_or_exceeded_cap(self):
        state = self.panic_state
        prefix = (state('baseline', 4, 0, 5, waves=0, total=0)
                  + state('natural_0', 2, 50, 5)
                  + state('natural_1', 2, 25, 30))
        drained = state('natural_2', 2, 0, 30)
        done = state('natural_3', 4, 0, 30)
        self.assertTrue(probe.classify_panic(prefix + drained + done)['panic_processed'])
        cases = (
            prefix + drained + state('natural_3', 4, 0, 30, waves=0, total=0),
            prefix + state('natural_2', 2, 0, 0, limit=0) + done,
            prefix + state('natural_2', 2, 0, 31) + done,
            prefix + state('natural_2', 2, 0, 30, enabled=0) + done,
            prefix + state('natural_2', 4, 0, 30),
            prefix + drained,
            prefix + drained + done + done,
        )
        for case in cases:
            with self.subTest(case=case):
                self.assertFalse(probe.classify_panic(case)['panic_processed'])

    def test_panic_materialization_cannot_be_inferred_from_empty_queue_alone(self):
        state = self.panic_state
        data = (state('baseline', 4, 0, 0, waves=0, total=0)
                + state('natural_0', 2, 50, 0)
                + state('natural_1', 2, 0, 0)
                + state('natural_2', 4, 0, 0))
        result = probe.classify_panic(data)
        self.assertTrue(result['panic_completed'])
        self.assertFalse(result['panic_materialized'])
        self.assertFalse(result['panic_processed'])

    def test_checkpoint_requires_actual_destination_and_authored_open_baseline(self):
        data = (
            'CAMPAIGN_TARGETS ([101] prop_door_rotating_checkpoint: checkpoint_entrance) ([108] info_changelevel: c1m2_c1m3_changelevel) ([852] postprocess_controller: fx_settings_interior)\n'
            'CAMPAIGN_VEC checkpoint_door -7504 -4584 438\n'
            'CAMPAIGN_DOOR initial 2 true\n'
            'CAMPAIGN_DOOR closed 0 false\n'
            'CAMPAIGN_DOOR closed_repeat 0 false\n'
            'CAMPAIGN_DOOR opened 2 true\n'
            'CAMPAIGN_DOOR player_closed 0 false\n')
        result = probe.classify_checkpoint_io(data)
        self.assertTrue(result['checkpoint_destination_verified'])
        self.assertTrue(result['checkpoint_io'])
        self.assertEqual(result, probe.classify_checkpoint_io(data.replace('\n', '\r\n')))
        for invalid in (
            data.replace('checkpoint_entrance', 'checkpoint_exit'),
            data.replace('-7504 -4584 438', '0 0 0'),
            data.replace('CAMPAIGN_DOOR initial 2 true', 'CAMPAIGN_DOOR initial 0 false'),
            data.replace('CAMPAIGN_DOOR opened 2 true', 'CAMPAIGN_DOOR opened 2 false'),
            data.replace('CAMPAIGN_DOOR player_closed 0 false', 'CAMPAIGN_DOOR player_closed 0 true'),
            data.replace('CAMPAIGN_DOOR initial 2 true\n', ''),
        ):
            with self.subTest(invalid=invalid):
                self.assertFalse(probe.classify_checkpoint_io(invalid)['checkpoint_io'])


if __name__ == '__main__':
    unittest.main()
