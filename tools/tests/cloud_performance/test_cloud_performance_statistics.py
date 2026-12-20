"""Offline cloud performance analysis tests."""

from __future__ import annotations

import contextlib
import copy
import hashlib
import io
import json
import sys
import tempfile
import unittest
from datetime import datetime, timedelta, timezone
from pathlib import Path
from unittest import mock

from tools.cloud_performance import __main__ as cli
from tools.cloud_performance import analysis, infrastructure
from tools.cloud_performance.common import canonical, validate_config
from tools.tests.cloud_performance.cloud_performance_fixtures import config, phase_summary, write_json
from tools.tests.cloud_performance.analysis_fixtures import AnalysisTestBase, refresh_terminal_manifest


class AnalysisStatisticsTests(AnalysisTestBase):
    def test_complete_evidence_reports_pooled_percentiles(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            report = analysis.analyze(root)
            self.assertTrue(report["complete"])
            self.assertEqual(report["backends"]["d3d11"]["sample_count"], 200)
            self.assertIn("p99", report["backends"]["d3d11"]["summary"]["whole_frame_ns"])
            backend = report["backends"]["d3d11"]
            self.assertEqual(backend["presentation_measurement"], "unrecorded_legacy")
            self.assertEqual(backend["pacing_measurement"], "unrecorded_legacy")
            self.assertNotIn("present_mode", backend["render_device"])
            self.assertNotIn("start_lateness_ns", backend["summary"])
            pools = backend["cadence_pools"]
            self.assertEqual(set(pools), {"not_locked"})
            self.assertEqual(pools["not_locked"]["repetitions"], [1, 2])
            self.assertEqual(pools["not_locked"]["sample_count"], 200)
            self.assertEqual(pools["not_locked"]["summary"], backend["summary"])
            for phase in analysis.PACING_PHASES:
                self.assertNotIn(phase, pools["not_locked"]["summary"])

    def test_cadence_pool_percentiles_use_raw_samples_across_repetitions(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            for repetition, whole in ((1, 10), (2, 1000)):
                samples = [{
                    "ordinal": index, "update_ns": 1, "begin_ns": 2,
                    "record_submit_ns": 3, "present_ns": whole - 6,
                    "whole_frame_ns": whole, "scheduled_interval_ns": 16_666_667,
                } for index in range(100)]
                self.replace_samples(root, repetition, samples)

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            backend = report["backends"]["d3d11"]
            pool = backend["cadence_pools"]["not_locked"]
            self.assertEqual(pool["repetitions"], [1, 2])
            self.assertEqual(pool["sample_count"], 200)
            # Averaging the repetitions' percentiles would produce 505.
            self.assertEqual(pool["summary"]["whole_frame_ns"]["p50"], 10)
            self.assertEqual(pool["summary"]["whole_frame_ns"]["p99"], 1000)
            self.assertEqual(pool["summary"], backend["summary"])

    def test_first_repetition_with_long_present_is_retained_and_exposed(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            samples = [{
                "ordinal": ordinal, "update_ns": 1_000_000, "begin_ns": 0,
                "record_submit_ns": 2_000_000, "present_ns": 14_000_000,
                "whole_frame_ns": 17_000_000, "scheduled_interval_ns": 17_000_000,
            } for ordinal in range(100)]
            self.replace_samples(root, 1, samples)

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            backend = report["backends"]["d3d11"]
            first, second = backend["repetitions"]
            self.assertEqual(backend["sample_count"], 200)
            self.assertEqual(backend["summary"]["whole_frame_ns"]["p99"], 17_000_000)
            self.assertEqual([first["repetition"], second["repetition"]], [1, 2])
            self.assertEqual(first["sample_count"], 100)
            self.assertEqual(first["whole_frame_over_target_count"], 100)
            self.assertEqual(first["whole_frame_over_target_fraction"], 1.0)
            self.assertEqual(first["long_begin_or_present"]["present_count"], 100)
            self.assertEqual(first["long_begin_or_present"]["adjacent_transition_count"], 0)
            episode = first["long_begin_or_present"]["present"]
            self.assertEqual(episode["first_sample"], 0)
            self.assertEqual(episode["last_sample"], 99)
            self.assertEqual(episode["longest_consecutive_count"], 100)
            self.assertEqual(episode["longest_consecutive_start_sample"], 0)
            self.assertEqual(episode["longest_alternating_count"], 0)
            self.assertEqual(second["long_begin_or_present"]["either_count"], 0)
            self.assertEqual(backend["repetition_ranges"]["present_ns"]["p50"],
                             {"min": 79, "max": 14_000_000})
            self.assertEqual(first["source"], "output/results/result-d3d11-001.json")
            self.assertNotIn("scheduled_interval_ns", first["timing"])
            self.assertEqual(first["pacing_measurement"], "unrecorded_legacy")

    def test_alternating_begin_cost_does_not_turn_median_interval_into_rate(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            samples = [{
                "ordinal": ordinal, "update_ns": 200_000,
                "begin_ns": 30_000_000 if ordinal % 2 == 0 else 0,
                "record_submit_ns": 1_000_000, "present_ns": 100_000,
                "whole_frame_ns": 31_300_000 if ordinal % 2 == 0 else 1_300_000,
                "scheduled_interval_ns": 2_000_000 if ordinal % 2 == 0 else 31_333_334,
            } for ordinal in range(100)]
            self.replace_samples(root, 1, samples)

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            first = report["backends"]["d3d11"]["repetitions"][0]
            self.assertEqual(first["summary"]["scheduled_interval_ns"]["p50"], 2_000_000)
            self.assertEqual(first["cadence"]["mean_interval_ns"], 16_666_667)
            self.assertAlmostEqual(first["cadence"]["realized_hz"], 60, places=4)
            self.assertEqual(first["cadence"]["under_half_target_count"], 50)
            self.assertEqual(first["cadence"]["over_one_and_half_target_count"], 50)
            self.assertEqual(first["whole_frame_over_target_count"], 50)
            self.assertEqual(first["long_begin_or_present"]["begin_count"], 50)
            self.assertEqual(first["long_begin_or_present"]["present_count"], 0)
            self.assertEqual(first["long_begin_or_present"]["adjacent_transition_count"], 99)

    def test_mid_run_alternation_and_sustained_episode_keep_their_onsets(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            for repetition in (1, 2):
                samples = []
                for ordinal in range(100):
                    slow = (ordinal >= 30 and ordinal % 2 == 0 if repetition == 1
                            else ordinal >= 20)
                    samples.append({
                        "ordinal": ordinal, "update_ns": 200_000,
                        "begin_ns": 20_000_000 if slow else 0,
                        "record_submit_ns": 1_000_000, "present_ns": 100_000,
                        "whole_frame_ns": 21_300_000 if slow else 1_300_000,
                        "scheduled_interval_ns": 16_666_667,
                    })
                self.replace_samples(root, repetition, samples)

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            first, second = report["backends"]["d3d11"]["repetitions"]
            alternating = first["long_begin_or_present"]["begin"]
            self.assertEqual(alternating["count"], 35)
            self.assertEqual(alternating["first_sample"], 30)
            self.assertEqual(alternating["last_sample"], 98)
            self.assertEqual(alternating["longest_consecutive_count"], 1)
            self.assertEqual(alternating["longest_alternating_count"], 71)
            self.assertEqual(alternating["longest_alternating_start_sample"], 29)
            sustained = second["long_begin_or_present"]["begin"]
            self.assertEqual(sustained["count"], 80)
            self.assertEqual(sustained["first_sample"], 20)
            self.assertEqual(sustained["last_sample"], 99)
            self.assertEqual(sustained["longest_consecutive_count"], 80)
            self.assertEqual(sustained["longest_consecutive_start_sample"], 20)
            self.assertEqual(second["whole_frame_over_target"], sustained)
            self.assertIsNone(second["long_begin_or_present"]["present"]["first_sample"])

    def test_self_consistent_summary_cannot_hide_invalid_phase_arithmetic(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            path = root / "output" / "results" / "result-d3d11-001.json"
            samples = json.loads(path.read_text())["samples"]
            samples[0]["whole_frame_ns"] += 1
            self.replace_samples(root, 1, samples)

            report = analysis.analyze(root)

            self.assertFalse(report["complete"])
            self.assertEqual(report["analysis_withheld"], "result_validation_failed")
            self.assertIn("phase sum", report["error"])

    def test_recorded_pacing_and_present_policy_survive_analysis(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            self.record_policies(root)
            path = root / "output" / "results" / "result-d3d11-001.json"
            result = json.loads(path.read_text())

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            first = report["backends"]["d3d11"]["repetitions"][0]
            self.assertEqual(first["pacing_measurement"], "recorded")
            self.assertEqual(first["summary"]["start_lateness_ns"]["p99"], 100)
            self.assertEqual(first["summary"]["pacing_wait_ns"]["p99"], 1000)
            self.assertEqual(first["timing"]["deadline_policy"], "absolute_catch_up")
            self.assertEqual(first["render_device"]["requested_swap_interval"], 1)
            self.assertIsNone(first["render_device"]["reported_swap_interval"])
            self.assertEqual(first["presentation_measurement"], "recorded")
            backend = report["backends"]["d3d11"]
            self.assertEqual(backend["summary"]["pacing_wait_ns"]["count"], 200)
            self.assertEqual(backend["summary"]["start_lateness_ns"]["p99"], 100)
            self.assertEqual(backend["repetition_ranges"]["start_lateness_ns"]["p99"],
                             {"min": 100, "max": 100})
            self.assertEqual(backend["render_device"]["present_mode"], "dxgi_sync_interval")
            self.assertEqual(first["start_lateness_over_target"]["count"], 0)

            del result["samples"][0]["start_lateness_ns"]
            write_json(path, result)
            refresh_terminal_manifest(root / "output")
            self.assertEqual(analysis.analyze(root)["analysis_withheld"],
                             "result_validation_failed")

            result["samples"][0]["start_lateness_ns"] = 100
            del result["timing"]["deadline_policy"]
            write_json(path, result)
            refresh_terminal_manifest(root / "output")
            self.assertEqual(analysis.analyze(root)["analysis_withheld"],
                             "result_validation_failed")

    def test_persistent_lateness_is_reported_separately_from_frame_work(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            self.record_policies(root)
            path = root / "output" / "results" / "result-d3d11-001.json"
            result = json.loads(path.read_text())
            for sample in result["samples"][20:]:
                sample["start_lateness_ns"] = 20_000_000
                sample["pacing_wait_ns"] = 0
            for phase in analysis.PACING_PHASES:
                result["summary"][phase] = phase_summary(
                    [sample[phase] for sample in result["samples"]])
            write_json(path, result)
            refresh_terminal_manifest(root / "output")

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            backend = report["backends"]["d3d11"]
            first, second = backend["repetitions"]
            self.assertEqual(first["whole_frame_over_target_count"], 0)
            self.assertEqual(first["start_lateness_over_target"]["count"], 80)
            self.assertEqual(first["start_lateness_over_target"]["first_sample"], 20)
            self.assertEqual(first["start_lateness_over_target"]["longest_consecutive_count"], 80)
            self.assertEqual(second["start_lateness_over_target"]["count"], 0)
            self.assertEqual(backend["summary"]["start_lateness_ns"]["p99"], 20_000_000)
            self.assertEqual(backend["repetition_ranges"]["start_lateness_ns"]["p99"],
                             {"min": 100, "max": 20_000_000})

    def locked_samples(self, count: int, *, onset: int, whole_frame_ns: int = 16_664_000,
                       alternate: bool = False) -> list[dict]:
        """Free frames before the onset; after it the wait sits in present, not the pacer."""
        samples = []
        for ordinal in range(count):
            locked = ordinal >= onset
            if locked and alternate and ordinal % 2:
                present, wait = 1_000_000, 100
            elif locked and alternate:
                present, wait = 2 * whole_frame_ns - 4_000_000 - 3_000_000, 100
            elif locked:
                present, wait = whole_frame_ns - 3_000_000, 100
            else:
                present, wait = 40_000, 14_000_000
            samples.append({
                "ordinal": ordinal, "update_ns": 1_000_000, "begin_ns": 0,
                "record_submit_ns": 2_000_000, "present_ns": present,
                "whole_frame_ns": 3_000_000 + present,
                "scheduled_interval_ns": 16_666_667 if ordinal else 0,
                "pacing_wait_ns": wait, "start_lateness_ns": 24_000_000 if locked else 100,
            })
        return samples

    def test_wait_dominated_repetition_is_a_candidate_without_claiming_a_cause(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            self.record_policies(root)
            self.replace_samples(root, 1, self.locked_samples(100, onset=30))
            self.replace_samples(root, 2, self.locked_samples(100, onset=100))

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            backend = report["backends"]["d3d11"]
            first, second = backend["repetitions"]
            lock = first["presentation_lock"]
            self.assertEqual(lock["verdict"], "presentation_wait_candidate")
            self.assertTrue(lock["cadence_signature"])
            self.assertEqual(lock["tail_mean_update_record_submit_ns"], 3_000_000)
            self.assertEqual(lock["tail_mean_begin_present_ns"], 13_664_000)
            self.assertEqual(lock["pacer_idle_source"], "pacing_wait_ns")
            self.assertEqual(lock["tail_first_sample"], 30)
            self.assertEqual(lock["tail_sample_count"], 70)
            self.assertEqual(lock["minimum_tail_sample_count"], 60)
            self.assertEqual(lock["pacer_idle_count"], 70)
            self.assertEqual(lock["tail_mean_whole_frame_ns"], 16_664_000)
            self.assertEqual(lock["tail_mean_interval_ns"], 16_666_667)
            self.assertEqual(lock["tail_start_lateness_ns"],
                             {"first": 24_000_000, "last": 24_000_000,
                              "min": 24_000_000, "max": 24_000_000})
            # Keep observed counts; phase timing supports an inference, not a
            # claim that the recorded whole-frame cost can be discarded.
            self.assertEqual(first["whole_frame_over_target_count"], 0)
            self.assertEqual(first["long_begin_or_present"]["present_count"], 70)
            self.assertEqual(second["presentation_lock"]["verdict"], "not_locked")
            self.assertEqual(second["presentation_lock"]["tail_sample_count"], 0)
            self.assertIsNone(second["presentation_lock"]["tail_first_sample"])
            self.assertNotIn("tail_start_lateness_ns", second["presentation_lock"])
            self.assertEqual(backend["presentation_wait_candidate_repetitions"], [1])
            self.assertIn("presentation_lock", report["interpretation"])
            pools = backend["cadence_pools"]
            self.assertEqual(set(pools), {"not_locked", "presentation_wait_candidate"})
            candidate = pools["presentation_wait_candidate"]
            other = pools["not_locked"]
            self.assertEqual(candidate["repetitions"], [1])
            self.assertEqual(other["repetitions"], [2])
            # Classification is by the tail, but all 100 samples survive:
            # the first 30 pre-onset frames are not silently discarded.
            self.assertEqual(candidate["sample_count"], 100)
            self.assertEqual(candidate["summary"]["whole_frame_ns"]["min"], 3_040_000)
            self.assertEqual(candidate["summary"]["whole_frame_ns"]["p99"], 16_664_000)
            self.assertEqual(other["summary"]["whole_frame_ns"]["p99"], 3_040_000)
            self.assertEqual(backend["summary"]["whole_frame_ns"]["p99"], 16_664_000)
            self.assertEqual(sum(pool["sample_count"] for pool in pools.values()),
                             backend["sample_count"])
            for phase in backend["summary"]:
                self.assertEqual(sum(pool["summary"][phase]["count"] for pool in pools.values()),
                                 backend["summary"][phase]["count"])
            self.assertIn("cadence_pools", report["interpretation"])

    def test_work_and_mixed_cost_cadence_signatures_do_not_claim_presentation_lock(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            self.record_policies(root)
            for repetition, update, record, begin, present in (
                    (1, 16_750_000, 100_000, 30_000, 20_000),
                    (2, 10_000_000, 100_000, 30_000, 6_770_000)):
                samples = [{
                    "ordinal": index, "update_ns": update, "record_submit_ns": record,
                    "begin_ns": begin, "present_ns": present,
                    "whole_frame_ns": 16_900_000,
                    "scheduled_interval_ns": 16_900_100,
                    "pacing_wait_ns": 100,
                    "start_lateness_ns": (index + 1) * (16_900_100 - 16_666_667),
                } for index in range(100)]
                self.replace_samples(root, repetition, samples)

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            backend = report["backends"]["d3d11"]
            first, second = backend["repetitions"]
            self.assertEqual(first["presentation_lock"]["verdict"], "work_limited")
            self.assertEqual(first["presentation_lock"]["tail_mean_update_record_submit_ns"],
                             16_850_000)
            self.assertEqual(first["long_begin_or_present"]["either_count"], 0)
            self.assertEqual(first["whole_frame_over_target_count"], 100)
            self.assertEqual(second["presentation_lock"]["verdict"], "ambiguous_cadence")
            self.assertTrue(first["presentation_lock"]["cadence_signature"])
            self.assertTrue(second["presentation_lock"]["cadence_signature"])
            self.assertEqual(backend["presentation_wait_candidate_repetitions"], [])
            pools = backend["cadence_pools"]
            self.assertEqual(set(pools), {"work_limited", "ambiguous_cadence"})
            self.assertEqual(pools["work_limited"]["repetitions"], [1])
            self.assertEqual(pools["ambiguous_cadence"]["repetitions"], [2])
            self.assertEqual(pools["work_limited"]["summary"]["update_ns"]["p99"],
                             16_750_000)
            self.assertEqual(pools["ambiguous_cadence"]["summary"]["update_ns"]["p99"],
                             10_000_000)
            self.assertEqual(sum(pool["sample_count"] for pool in pools.values()),
                             backend["sample_count"])

    def test_alternating_lock_is_recognised_from_the_tail_mean(self):
        # Vulkan's two-slot ring against three FIFO images blocks every second
        # frame for two periods; the median whole frame is nowhere near the
        # period, the mean over the tail is exactly it.
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            self.record_policies(root)
            self.replace_samples(root, 1, self.locked_samples(100, onset=0, alternate=True))

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            first = report["backends"]["d3d11"]["repetitions"][0]
            self.assertEqual(first["summary"]["whole_frame_ns"]["p50"], 4_000_000)
            self.assertEqual(first["presentation_lock"]["verdict"],
                             "presentation_wait_candidate")
            self.assertEqual(first["presentation_lock"]["tail_first_sample"], 0)
            self.assertEqual(first["presentation_lock"]["tail_mean_whole_frame_ns"], 16_664_000)
            self.assertEqual(first["long_begin_or_present"]["present_count"], 50)

    def test_catch_up_and_short_idle_tails_are_not_locks(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            self.record_policies(root)
            # An idle tail shorter than a second: the pacer stopped waiting
            # only for the last frames, which is a catch-up, not a lock.
            self.replace_samples(root, 1, self.locked_samples(100, onset=50))
            # An idle tail whose frames are far shorter than the period: a
            # late loop catching up, with nothing blocking it.
            samples = self.locked_samples(100, onset=0)
            for sample in samples:
                sample["present_ns"] = 40_000
                sample["whole_frame_ns"] = 3_040_000
            self.replace_samples(root, 2, samples)

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            backend = report["backends"]["d3d11"]
            first, second = backend["repetitions"]
            self.assertEqual(first["presentation_lock"]["verdict"], "not_locked")
            self.assertEqual(first["presentation_lock"]["tail_sample_count"], 50)
            self.assertEqual(first["presentation_lock"]["tail_first_sample"], 50)
            self.assertEqual(second["presentation_lock"]["verdict"], "not_locked")
            self.assertEqual(second["presentation_lock"]["tail_sample_count"], 100)
            self.assertEqual(second["presentation_lock"]["tail_mean_whole_frame_ns"], 3_040_000)
            self.assertEqual(backend["presentation_wait_candidate_repetitions"], [])

    def test_legacy_lock_is_read_from_the_gap_and_cannot_see_the_first_sample(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.evidence(root)
            samples = self.locked_samples(100, onset=0)
            for sample in samples:
                for phase in analysis.PACING_PHASES:
                    del sample[phase]
            self.replace_samples(root, 1, samples)

            report = analysis.analyze(root)

            self.assertTrue(report["complete"])
            first = report["backends"]["d3d11"]["repetitions"][0]
            self.assertEqual(first["pacing_measurement"], "unrecorded_legacy")
            lock = first["presentation_lock"]
            self.assertEqual(lock["verdict"], "presentation_wait_candidate")
            self.assertEqual(lock["pacer_idle_source"], "frame_end_to_next_start")
            self.assertEqual(lock["tail_first_sample"], 1)
            self.assertEqual(lock["tail_sample_count"], 99)
            self.assertNotIn("tail_start_lateness_ns", lock)
            self.assertEqual(report["backends"]["d3d11"]["presentation_wait_candidate_repetitions"], [1])



if __name__ == "__main__":
    unittest.main()
