"""W3D skeletons and animations for retarget.py: reads a hierarchy (W3D_CHUNK_HIERARCHY 0x100) and one frame of an
uncompressed animation, writes an uncompressed animation (W3D_CHUNK_ANIMATION 0x200: a header, then one channel per
pivot and axis, layout of Core/Libraries/Source/WWVegas/WW3D2/w3d_file.h). The engine composes a pivot as
parent * base transform * translate(channel X Y Z) * rotate(channel Q) (HTreeClass::Anim_Update); quaternions are x y z w.
"""
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from w3d_writer import chunk, name_field  # noqa: E402

ANIMATION = 0x00000200
ANIMATION_HEADER = 0x00000201
ANIMATION_CHANNEL = 0x00000202
ANIMATION_VERSION = (4 << 16) | 1
CHANNEL_Q = 6


def chunks(d, s, e):
    while s < e:
        t, sz = struct.unpack('<II', d[s:s + 8])
        sz &= 0x7fffffff
        yield t, s + 8, s + 8 + sz
        s += 8 + sz


def qmul(a, b):  # quaternions as (x, y, z, w)
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return np.array([aw * bx + ax * bw + ay * bz - az * by,
                     aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw,
                     aw * bw - ax * bx - ay * by - az * bz])


def qconj(q):
    return np.array([-q[0], -q[1], -q[2], q[3]])


def qrot(q, v):
    return qmul(qmul(q, np.array([v[0], v[1], v[2], 0.0])), qconj(q))[:3]


def qnorm(q):
    return q / np.linalg.norm(q)


def qbetween(u, v):
    u = u / np.linalg.norm(u)
    v = v / np.linalg.norm(v)
    c = np.cross(u, v)
    d = np.dot(u, v)
    if d < -0.999999:
        axis = np.cross(u, [1, 0, 0]) if abs(u[0]) < 0.9 else np.cross(u, [0, 1, 0])
        axis /= np.linalg.norm(axis)
        return np.array([axis[0], axis[1], axis[2], 0.0])
    return qnorm(np.array([c[0], c[1], c[2], 1.0 + d]))


class Hierarchy:
    def __init__(self, path):
        d = open(path, 'rb').read()
        self.name = None
        self.pivots = []  # (name, parent, translation, rotation xyzw)
        for t, s, e in chunks(d, 0, len(d)):
            if t != 0x100:
                continue
            for t2, s2, e2 in chunks(d, s, e):
                if t2 == 0x101:
                    self.name = d[s2 + 4:s2 + 20].split(b'\0')[0].decode()
                if t2 == 0x102:
                    k = s2
                    while k + 60 <= e2:
                        name = d[k:k + 16].split(b'\0')[0].decode()
                        parent = struct.unpack('<i', d[k + 16:k + 20])[0]
                        tr = np.array(struct.unpack('<3f', d[k + 20:k + 32]))
                        q = np.array(struct.unpack('<4f', d[k + 44:k + 60]))
                        self.pivots.append((name, parent, tr, q))
                        k += 60
        self.index = {p[0]: i for i, p in enumerate(self.pivots)}

    def world(self, local_rotations=None, local_translations=None):
        """World (position, rotation) of every pivot; optional per-pivot animation (rotation after base, translation offset)."""
        pos = []
        rot = []
        for i, (name, parent, tr, q) in enumerate(self.pivots):
            t = tr.copy()
            r = q.copy()
            if local_translations is not None and i in local_translations:
                t = t + qrot(q, local_translations[i])
            if local_rotations is not None and i in local_rotations:
                r = qmul(q, local_rotations[i])
            if parent < 0:
                pos.append(t)
                rot.append(r)
            else:
                pos.append(pos[parent] + qrot(rot[parent], t))
                rot.append(qnorm(qmul(rot[parent], r)))
        return pos, rot


def write_animation(path, name, hierarchy_name, frame_rate, rotations, translations):
    """rotations: {pivot: array (frames, 4) xyzw}; translations: {pivot: array (frames, 3)} (offsets in the base frame)."""
    frames = len(next(iter(rotations.values())))
    body = chunk(ANIMATION_HEADER,
                 struct.pack('<I', ANIMATION_VERSION) + name_field(name) + name_field(hierarchy_name)
                 + struct.pack('<II', frames, frame_rate))

    def channel(pivot, flags, data):
        data = np.asarray(data, dtype='<f4')
        vector_length = 1 if data.ndim == 1 else data.shape[1]
        return chunk(ANIMATION_CHANNEL, struct.pack('<6H', 0, frames - 1, vector_length, flags, pivot, 0) + data.tobytes())

    for pivot in sorted(set(rotations) | set(translations)):
        if pivot in translations:
            for axis in range(3):
                body += channel(pivot, axis, translations[pivot][:, axis])
        if pivot in rotations:
            body += channel(pivot, CHANNEL_Q, rotations[pivot])
    with open(path, 'wb') as f:
        f.write(chunk(ANIMATION, body, container=True))


def read_animation_frame(path, frame=0):
    """An uncompressed W3D animation's channels at one frame: ({pivot: rotation xyzw}, {pivot: translation})."""
    d = open(path, 'rb').read()
    rotations = {}
    translations = {}
    for t, s, e in chunks(d, 0, len(d)):
        if t != ANIMATION:
            raise ValueError('not an uncompressed animation: %s' % path)
        for t2, s2, e2 in chunks(d, s, e):
            if t2 != ANIMATION_CHANNEL:
                continue
            first, last, vector_length, flags, pivot, pad = struct.unpack('<6H', d[s2:s2 + 12])
            f = min(max(frame, first), last) - first
            values = struct.unpack('<%df' % vector_length, d[s2 + 12 + 4 * vector_length * f:s2 + 12 + 4 * vector_length * (f + 1)])
            if flags == CHANNEL_Q:
                rotations[pivot] = np.array(values)
            elif flags in (0, 1, 2):
                translations.setdefault(pivot, np.zeros(3))[flags] = values[0]
    return rotations, translations


class Animation:
    """A whole uncompressed W3D animation (END @feature fnc12 17/12/2026, for clip.py): its name, hierarchy name, frame
    rate and per pivot channels over all frames: rotations {pivot: array (frames, 4) xyzw}, translations {pivot: array
    (frames, 3)} (a missing axis is 0). A channel shorter than the clip holds its first and last values outside its
    range, as the engine does."""

    def __init__(self, name, hierarchy_name, frame_rate, frames, rotations, translations):
        self.name = name
        self.hierarchy_name = hierarchy_name
        self.frame_rate = frame_rate
        self.frames = frames
        self.rotations = rotations
        self.translations = translations

    @staticmethod
    def read(path):
        d = open(path, 'rb').read()
        name = hierarchy_name = None
        frames = frame_rate = 0
        channels = []
        for t, s, e in chunks(d, 0, len(d)):
            if t != ANIMATION:
                raise ValueError('not an uncompressed animation: %s' % path)
            for t2, s2, e2 in chunks(d, s, e):
                if t2 == ANIMATION_HEADER:
                    name = d[s2 + 4:s2 + 20].split(b'\0')[0].decode()
                    hierarchy_name = d[s2 + 20:s2 + 36].split(b'\0')[0].decode()
                    frames, frame_rate = struct.unpack('<II', d[s2 + 36:s2 + 44])
                elif t2 == ANIMATION_CHANNEL:
                    first, last, vector_length, flags, pivot, pad = struct.unpack('<6H', d[s2:s2 + 12])
                    count = last - first + 1
                    values = np.frombuffer(d[s2 + 12:s2 + 12 + 4 * vector_length * count], dtype='<f4')
                    channels.append((first, last, vector_length, flags, pivot, values.reshape(count, vector_length)))
        rotations = {}
        translations = {}
        for first, last, vector_length, flags, pivot, values in channels:
            full = np.empty((frames, vector_length))
            full[:first] = values[0]
            full[first:last + 1] = values
            full[last + 1:] = values[-1]
            if flags == CHANNEL_Q:
                rotations[pivot] = full
            elif flags in (0, 1, 2):
                translations.setdefault(pivot, np.zeros((frames, 3)))[:, flags] = full[:, 0]
        return Animation(name, hierarchy_name, frame_rate, frames, rotations, translations)

    def write(self, path):
        write_animation(path, self.name, self.hierarchy_name, self.frame_rate, self.rotations, self.translations)

    def frame_range(self, first, last):
        """Frames first..last (inclusive), in that order (last < first plays them backwards)."""
        step = 1 if last >= first else -1
        index = list(range(first, last + step, step))
        return Animation(self.name, self.hierarchy_name, self.frame_rate, len(index),
                         {p: v[index] for p, v in self.rotations.items()},
                         {p: v[index] for p, v in self.translations.items()})
