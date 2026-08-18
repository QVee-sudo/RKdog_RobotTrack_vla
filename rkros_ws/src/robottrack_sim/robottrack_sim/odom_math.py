"""ROS-independent quaternion math used by the simulation odometry adapter."""

from math import isfinite, sqrt
from typing import Iterable, Tuple


Vector3Tuple = Tuple[float, float, float]
QuaternionTuple = Tuple[float, float, float, float]


def all_finite(values: Iterable[float]) -> bool:
    return all(isfinite(value) for value in values)


def normalize_quaternion(quaternion: QuaternionTuple) -> QuaternionTuple:
    if not all_finite(quaternion):
        raise ValueError("quaternion contains a non-finite value")
    x, y, z, w = quaternion
    norm = sqrt(x * x + y * y + z * z + w * w)
    if norm <= 1.0e-12:
        raise ValueError("quaternion norm is zero")
    return (x / norm, y / norm, z / norm, w / norm)


def quaternion_conjugate(quaternion: QuaternionTuple) -> QuaternionTuple:
    x, y, z, w = quaternion
    return (-x, -y, -z, w)


def quaternion_multiply(
    lhs: QuaternionTuple, rhs: QuaternionTuple
) -> QuaternionTuple:
    lx, ly, lz, lw = lhs
    rx, ry, rz, rw = rhs
    return (
        lw * rx + lx * rw + ly * rz - lz * ry,
        lw * ry - lx * rz + ly * rw + lz * rx,
        lw * rz + lx * ry - ly * rx + lz * rw,
        lw * rw - lx * rx - ly * ry - lz * rz,
    )


def rotate_vector(
    quaternion: QuaternionTuple, vector: Vector3Tuple
) -> Vector3Tuple:
    q = normalize_quaternion(quaternion)
    vector_quaternion = (vector[0], vector[1], vector[2], 0.0)
    rotated = quaternion_multiply(
        quaternion_multiply(q, vector_quaternion), quaternion_conjugate(q)
    )
    return (rotated[0], rotated[1], rotated[2])


def relative_pose(
    origin_position: Vector3Tuple,
    origin_orientation: QuaternionTuple,
    position: Vector3Tuple,
    orientation: QuaternionTuple,
) -> Tuple[Vector3Tuple, QuaternionTuple]:
    if not all_finite(origin_position + position):
        raise ValueError("position contains a non-finite value")
    origin_q = normalize_quaternion(origin_orientation)
    current_q = normalize_quaternion(orientation)
    delta = (
        position[0] - origin_position[0],
        position[1] - origin_position[1],
        position[2] - origin_position[2],
    )
    inverse_origin = quaternion_conjugate(origin_q)
    local_position = rotate_vector(inverse_origin, delta)
    local_orientation = normalize_quaternion(
        quaternion_multiply(inverse_origin, current_q)
    )
    return local_position, local_orientation


def relative_vector(
    origin_orientation: QuaternionTuple, vector: Vector3Tuple
) -> Vector3Tuple:
    if not all_finite(vector):
        raise ValueError("vector contains a non-finite value")
    return rotate_vector(
        quaternion_conjugate(normalize_quaternion(origin_orientation)), vector
    )
