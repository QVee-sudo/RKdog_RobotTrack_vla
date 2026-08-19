import math
import sys
from pathlib import Path

import pytest

PACKAGE_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PACKAGE_ROOT))

from robottrack_sim.odom_math import (
    normalize_quaternion,
    relative_pose,
    relative_vector,
)


def yaw_quaternion(yaw):
    return (0.0, 0.0, math.sin(yaw / 2.0), math.cos(yaw / 2.0))


def test_first_pose_maps_to_local_origin():
    position, orientation = relative_pose(
        (3.0, -2.0, 0.6),
        yaw_quaternion(0.4),
        (3.0, -2.0, 0.6),
        yaw_quaternion(0.4),
    )
    assert position == pytest.approx((0.0, 0.0, 0.0))
    assert orientation == pytest.approx((0.0, 0.0, 0.0, 1.0))


def test_world_motion_is_rotated_into_initial_body_heading():
    position, _ = relative_pose(
        (1.0, 1.0, 0.0),
        yaw_quaternion(math.pi / 2.0),
        (1.0, 2.0, 0.0),
        yaw_quaternion(math.pi / 2.0),
    )
    assert position == pytest.approx((1.0, 0.0, 0.0), abs=1.0e-9)
    velocity = relative_vector(yaw_quaternion(math.pi / 2.0), (0.0, 2.0, 0.0))
    assert velocity == pytest.approx((2.0, 0.0, 0.0), abs=1.0e-9)


def test_relative_orientation_preserves_turn_direction():
    _, orientation = relative_pose(
        (0.0, 0.0, 0.0),
        yaw_quaternion(0.25),
        (0.0, 0.0, 0.0),
        yaw_quaternion(0.75),
    )
    assert orientation == pytest.approx(yaw_quaternion(0.5), abs=1.0e-9)


def test_invalid_quaternion_fails_closed():
    with pytest.raises(ValueError):
        normalize_quaternion((0.0, 0.0, 0.0, 0.0))
    with pytest.raises(ValueError):
        normalize_quaternion((0.0, 0.0, float("nan"), 1.0))
