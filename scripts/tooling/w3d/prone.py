#!/usr/bin/env python3
"""Make the prone clips of a Generals infantry skeleton: getting down, getting up, lying, the crawl, aiming and firing
lying, and dying lying (END @feature fnc12 17/12/2026, Pripyat V3's crawl; the engine's ProneStanceUpdate).

    prone.py <SKL.w3d> <stand anim.w3d> <aim anim.w3d> <out dir> <prefix>

writes <out dir>/<prefix>_dn.w3d (get down), _up (get up), _id (lying, a loop), _cr (the crawl, a loop), _at (aim and
fire lying, as long as the aim clip) and _dt (dying lying): each one uncompressed W3D animation named <PREFIX>_<XX> on
that skeleton (W3D_CHUNK_ANIMATION, the layout of w3dlib.py). Standard library only (it runs where END's maps are
built, scripts/release/build-end-maps.sh).

Nothing is captured: the poses are built from the skeleton and two of EA's clips of it. The stand clip's first frame
is where the get-down starts and the get-up ends. The aim clip's first frame gives how the unit holds its weapon: the
weapon (the pivots off the body: a rifle, a launcher) and the hands keep, relative to each other, where they are in
it, moved down to the ground in front of the lying body's right shoulder. The body lies face down along +X (the unit's
front), the pelvis behind the origin, the chest over it, the head raised to look ahead. Both rigs of Generals'
infantry are known: the plain one (the pelvis is the prefix bone; SPINE1, HEAD, UPPERA, HAND, THIGH, FOOT) and the
3ds Max Biped (PELVIS, SPINE, SPINE1, NECK, HEAD, CLAVIC, UPPERA, FOREAR, HAND, THIGH, CALF, FOOT, TOE0). A pose is
the world position and rotation of every pivot; EA's clips also move a limb's pivots (a limb's length may change), so
every pivot gets a rotation and a translation channel for every frame.
"""
import math
import os
import struct
import sys

ANIMATION = 0x00000200
ANIMATION_HEADER = 0x00000201
ANIMATION_CHANNEL = 0x00000202
ANIMATION_VERSION = (4 << 16) | 1
CHANNEL_Q = 6
COMPRESSED_ANIMATION = 0x00000280
COMPRESSED_ANIMATION_HEADER = 0x00000281
COMPRESSED_ANIMATION_CHANNEL = 0x00000282
HIERARCHY = 0x00000100
HIERARCHY_HEADER = 0x00000101
PIVOTS = 0x00000102
FRAME_RATE = 30
IDENTITY = (0.0, 0.0, 0.0, 1.0)


# ---- vectors (x, y, z) and quaternions (x, y, z, w) ------------------------------------------------------------
def add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def scale(a, k):
    return (a[0] * k, a[1] * k, a[2] * k)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def length(a):
    return math.sqrt(dot(a, a))


def lerp(a, b, t):
    return tuple(x * (1 - t) + y * t for x, y in zip(a, b))


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qconj(q):
    return (-q[0], -q[1], -q[2], q[3])


def qnorm(q):
    n = math.sqrt(dot(q, q))
    return tuple(x / n for x in q)


def qrot(q, v):
    return qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qconj(q))[:3]


def qbetween(u, v):
    u = scale(u, 1 / length(u))
    v = scale(v, 1 / length(v))
    c = cross(u, v)
    d = dot(u, v)
    if d < -0.999999:
        axis = cross(u, (1, 0, 0)) if abs(u[0]) < 0.9 else cross(u, (0, 1, 0))
        axis = scale(axis, 1 / length(axis))
        return (axis[0], axis[1], axis[2], 0.0)
    return qnorm((c[0], c[1], c[2], 1.0 + d))


def axis_angle(axis, angle):
    s = math.sin(angle / 2)
    return (axis[0] * s, axis[1] * s, axis[2] * s, math.cos(angle / 2))


def yaw(angle):
    return axis_angle((0, 0, 1), angle)


def pitch(angle):
    """About +Y: +Z (up) turns towards +X (forward) for a positive angle, +X (the front) down."""
    return axis_angle((0, 1, 0), angle)


def roll(angle):
    return axis_angle((1, 0, 0), angle)


def slerp(a, b, t):
    if dot(a, b) < 0:
        b = tuple(-x for x in b)
    d = max(-1.0, min(1.0, dot(a, b)))
    if d > 0.9995:
        return qnorm(lerp(a, b, t))
    angle = math.acos(d)
    k0 = math.sin((1 - t) * angle) / math.sin(angle)
    k1 = math.sin(t * angle) / math.sin(angle)
    return tuple(k0 * x + k1 * y for x, y in zip(a, b))


def ease(t):
    return t * t * (3 - 2 * t)


# ---- W3D ---------------------------------------------------------------------------------------------------------
def chunks(data, start, end):
    while start < end:
        kind, size = struct.unpack_from('<II', data, start)
        size &= 0x7fffffff
        yield kind, start + 8, start + 8 + size
        start += 8 + size


def name_of(data, at):
    return data[at:at + 16].split(b'\0')[0].decode('latin-1')


def name_field(name):
    return name.encode('latin-1')[:15].ljust(16, b'\0')


def chunk(kind, body, container=False):
    return struct.pack('<II', kind, len(body) | (0x80000000 if container else 0)) + body


class Hierarchy:
    """A W3D skeleton: its name and pivots (name, parent, translation, rotation)."""

    def __init__(self, path):
        data = open(path, 'rb').read()
        self.name = None
        self.pivots = []
        for kind, start, end in chunks(data, 0, len(data)):
            if kind != HIERARCHY:
                continue
            for kind2, start2, end2 in chunks(data, start, end):
                if kind2 == HIERARCHY_HEADER:
                    self.name = name_of(data, start2 + 4)
                elif kind2 == PIVOTS:
                    at = start2
                    while at + 60 <= end2:
                        parent = struct.unpack_from('<i', data, at + 16)[0]
                        translation = struct.unpack_from('<3f', data, at + 20)
                        rotation = struct.unpack_from('<4f', data, at + 44)
                        self.pivots.append((name_of(data, at), parent, translation, rotation))
                        at += 60

    def world(self, rotations, translations):
        """Every pivot's world (position, rotation) under animation channels (the engine's parent * base *
        translate * rotate)."""
        pose = []
        for i, (name, parent, translation, rotation) in enumerate(self.pivots):
            offset = add(translation, qrot(rotation, translations.get(i, (0, 0, 0))))
            local = qmul(rotation, rotations.get(i, IDENTITY))
            if parent < 0:
                pose.append((offset, qnorm(local)))
            else:
                parent_position, parent_rotation = pose[parent]
                pose.append((add(parent_position, qrot(parent_rotation, offset)), qnorm(qmul(parent_rotation, local))))
        return pose

    def channels(self, pose):
        """The inverse: each pivot's rotation and translation channel for a world pose."""
        rotations = {}
        translations = {}
        for i, (name, parent, translation, rotation) in enumerate(self.pivots):
            position, world_rotation = pose[i]
            parent_position, parent_rotation = pose[parent] if parent >= 0 else ((0.0, 0.0, 0.0), IDENTITY)
            offset = qrot(qconj(parent_rotation), sub(position, parent_position))
            translations[i] = qrot(qconj(rotation), sub(offset, translation))
            rotations[i] = qnorm(qmul(qconj(rotation), qmul(qconj(parent_rotation), world_rotation)))
        return rotations, translations


class Animation:
    """A W3D animation's frame count and its channels at one frame: uncompressed (W3D_CHUNK_ANIMATION) or time coded
    (W3D_CHUNK_COMPRESSED_ANIMATION, flavor 0: each channel's keys hold until the next one)."""

    def __init__(self, path):
        data = open(path, 'rb').read()
        self.frames = 0
        self.channels = []
        for kind, start, end in chunks(data, 0, len(data)):
            if kind == COMPRESSED_ANIMATION:
                self.read_time_coded(data, start, end, path)
                continue
            if kind != ANIMATION:
                raise SystemExit('not a W3D animation: %s' % path)
            for kind2, start2, end2 in chunks(data, start, end):
                if kind2 == ANIMATION_HEADER:
                    self.frames = struct.unpack_from('<I', data, start2 + 36)[0]
                elif kind2 == ANIMATION_CHANNEL:
                    first, last, vector_length, flags, pivot, pad = struct.unpack_from('<6H', data, start2)
                    count = last - first + 1
                    values = struct.unpack_from('<%df' % (vector_length * count), data, start2 + 12)
                    self.channels.append((first, last, vector_length, flags, pivot, values))

    def read_time_coded(self, data, start, end, path):
        for kind, start2, end2 in chunks(data, start, end):
            if kind == COMPRESSED_ANIMATION_HEADER:
                self.frames, rate, flavor = struct.unpack_from('<IHH', data, start2 + 36)
                if flavor != 0:
                    raise SystemExit('an adaptive delta W3D animation is not read: %s' % path)
            elif kind == COMPRESSED_ANIMATION_CHANNEL:
                count, pivot, vector_length, flags = struct.unpack_from('<IHBB', data, start2)
                keys = []
                at = start2 + 8
                for _ in range(count):
                    time = struct.unpack_from('<I', data, at)[0] & 0x7fffffff
                    keys.append((time, struct.unpack_from('<%df' % vector_length, data, at + 4)))
                    at += 4 + 4 * vector_length
                # As the uncompressed channels: one value per frame from 0 to the last key.
                last = keys[-1][0]
                values = []
                k = 0
                for f in range(last + 1):
                    while k + 1 < len(keys) and keys[k + 1][0] <= f:
                        k += 1
                    values.extend(keys[k][1])
                # EA's files mark the channels ANIM_CHANNEL_X, _Y, _Z and _Q (w3d_file.h); _TIMECODED_X .. _Q are read too.
                kind_of = {0: 0, 1: 1, 2: 2, CHANNEL_Q: CHANNEL_Q, 7: 0, 8: 1, 9: 2, 10: CHANNEL_Q}.get(flags)
                if kind_of is not None:
                    self.channels.append((0, last, vector_length, kind_of, pivot, values))

    def at(self, frame):
        rotations = {}
        translations = {}
        for first, last, vector_length, flags, pivot, values in self.channels:
            f = min(max(frame, first), last) - first
            value = values[vector_length * f:vector_length * (f + 1)]
            if flags == CHANNEL_Q:
                rotations[pivot] = tuple(value)
            elif flags in (0, 1, 2):
                current = list(translations.get(pivot, (0.0, 0.0, 0.0)))
                current[flags] = value[0]
                translations[pivot] = tuple(current)
        return rotations, translations


def write_animation(path, name, hierarchy_name, rotations, translations):
    """rotations, translations: {pivot: [per frame]}."""
    frames = len(next(iter(rotations.values())))
    body = chunk(ANIMATION_HEADER, struct.pack('<I', ANIMATION_VERSION) + name_field(name) + name_field(hierarchy_name)
                 + struct.pack('<II', frames, FRAME_RATE))
    for pivot in sorted(rotations):
        for axis in range(3):
            values = [t[axis] for t in translations[pivot]]
            body += chunk(ANIMATION_CHANNEL, struct.pack('<6H', 0, frames - 1, 1, axis, pivot, 0)
                          + struct.pack('<%df' % frames, *values))
        values = [x for q in rotations[pivot] for x in q]
        body += chunk(ANIMATION_CHANNEL, struct.pack('<6H', 0, frames - 1, 4, CHANNEL_Q, pivot, 0)
                      + struct.pack('<%df' % len(values), *values))
    with open(path, 'wb') as out:
        out.write(chunk(ANIMATION, body, container=True))


# ---- the body ----------------------------------------------------------------------------------------------------
class Skeleton:
    """The skeleton's pivots and which of them are what part of the body."""

    def __init__(self, path):
        self.hierarchy = Hierarchy(path)
        self.names = [p[0] for p in self.hierarchy.pivots]
        prefix = next(name[:-len(' HEAD')] for name in self.names if name.endswith(' HEAD'))
        self.biped = (prefix + ' PELVIS') in self.names

        def find(part):
            for i, name in enumerate(self.names):
                rest = name[len(prefix) + 1:] if name.startswith(prefix + ' ') else None
                if part == '' and name == prefix:
                    return i
                if part and rest is not None and (rest == part or (len(part) > 4 and rest.startswith(part))):
                    return i
            return None

        self.top = find('')
        self.pelvis = find('PELVIS') if self.biped else self.top
        self.spine = [i for i in (find('SPINE'), find('SPINE1'), find('NECK')) if i is not None]
        self.head = find('HEAD')
        self.arms = {}
        self.legs = {}
        for side in ('L', 'R'):
            self.arms[side] = [i for i in (find(side + ' CLAVIC'), find(side + ' UPPERA'), find(side + ' FOREAR'),
                                           find(side + ' HAND')) if i is not None]
            self.legs[side] = [i for i in (find(side + ' THIGH'), find(side + ' CALF'), find(side + ' FOOT'),
                                           find(side + ' TOE0')) if i is not None]
        self.body = {i for i in [self.top, self.pelvis, self.head] + self.spine if i is not None}
        for chain in list(self.arms.values()) + list(self.legs.values()):
            self.body.update(chain)

    def parent(self, i):
        return self.hierarchy.pivots[i][1]

    def subtree(self, root):
        found = {root}
        for i in range(len(self.names)):
            if self.parent(i) in found:
                found.add(i)
        return found


def rigid(pose, pivots, about, rotation, offset):
    """The pivots of a pose turned by rotation about the point about, then moved by offset."""
    return {i: (add(add(about, qrot(rotation, sub(pose[i][0], about))), offset), qnorm(qmul(rotation, pose[i][1])))
            for i in pivots}


class ProneMaker:
    def __init__(self, skeleton_path, stand_path, aim_path):
        self.skeleton = Skeleton(skeleton_path)
        s = self.skeleton
        self.stand = s.hierarchy.world(*Animation(stand_path).at(0))
        aim_animation = Animation(aim_path)
        self.aim_frames = aim_animation.frames
        self.aim = s.hierarchy.world(*aim_animation.at(0))
        # Pivots off the body: hanging off the root (a weapon in the hands, a pack on the back) or off a body bone.
        hands = [self.aim[s.arms[side][-1]][0] for side in ('L', 'R')]
        self.weapon = set()
        self.carried = set()
        for i, (name, parent, translation, rotation) in enumerate(s.hierarchy.pivots):
            if i in s.body or parent < 0 or parent in s.body or parent in self.weapon or parent in self.carried:
                continue
            if s.top in s.subtree(i):
                continue  # the root pivots above the body
            near_hand = min(length(sub(self.aim[i][0], hand)) for hand in hands)
            if near_hand < 4.0 or 'GUN' in name.upper():
                self.weapon |= s.subtree(i)
            else:
                self.carried |= s.subtree(i)
        # Pivots that hang off a body bone (a parachute's attach point) go with that bone.
        self.attached = [i for i in range(len(s.names)) if i not in s.body and s.parent(i) in s.body]

    def follow_attached(self, pose, reference):
        s = self.skeleton
        for i in self.attached:
            parent = s.parent(i)
            relative_position = qrot(qconj(reference[parent][1]), sub(reference[i][0], reference[parent][0]))
            relative_rotation = qmul(qconj(reference[parent][1]), reference[i][1])
            pose[i] = (add(pose[parent][0], qrot(pose[parent][1], relative_position)),
                       qnorm(qmul(pose[parent][1], relative_rotation)))
            for j in sorted(s.subtree(i) - {i}):
                p = s.parent(j)
                rp = qrot(qconj(reference[p][1]), sub(reference[j][0], reference[p][0]))
                rr = qmul(qconj(reference[p][1]), reference[j][1])
                pose[j] = (add(pose[p][0], qrot(pose[p][1], rp)), qnorm(qmul(pose[p][1], rr)))

    def keep_above_ground(self, pose):
        """Nothing under the ground: a weapon or a pack is lifted whole, a hand or a foot on its own."""
        s = self.skeleton
        groups = [self.weapon] + [s.subtree(i) for i in self.carried if s.parent(i) not in self.carried]
        for group in groups:
            if not group:
                continue
            # A pivot far away (the RPG's warhead, parked out of sight between shots) does not count.
            near = [pose[i][0][2] for i in group if length(sub(pose[i][0], pose[s.pelvis][0])) < 40.0]
            if not near:
                continue
            lowest = min(near)
            if lowest < 0.25:
                for i in group:
                    pose[i] = (add(pose[i][0], (0, 0, 0.25 - lowest)), pose[i][1])
        for chain in list(s.arms.values()) + list(s.legs.values()):
            changed = False
            for j in chain[1:]:
                if pose[j][0][2] < 0.3:
                    pose[j] = ((pose[j][0][0], pose[j][0][1], 0.3), pose[j][1])
                    changed = True
            if changed:
                self.aim_chain(pose, chain)

    def aim_chain(self, pose, chain):
        """Each bone of a limb but the last turned the least to point at the next one's pivot."""
        s = self.skeleton
        for a, b in zip(chain, chain[1:]):
            local_direction = s.hierarchy.pivots[b][2]
            if length(local_direction) < 1e-6:
                continue
            position, rotation = pose[a]
            current = qrot(rotation, local_direction)
            wanted = sub(pose[b][0], position)
            if length(wanted) > 1e-6:
                pose[a] = (position, qnorm(qmul(qbetween(current, wanted), rotation)))

    # ---- poses ---------------------------------------------------------------------------------------------------
    def lying(self, torso_pitch=math.radians(80), head_lift=math.radians(62), pelvis=(-2.2, 0.0, 1.1), spread=0.12,
              weapon_shift=(0.0, 0.0, 0.0), arm_reach=(0.0, 0.0), leg_bend=(0.0, 0.0), sway=0.0, head_turn=0.0,
              weapon_turn=None):
        """The stand pose's body turned face down; the aim pose's weapon and hands before its right shoulder."""
        s = self.skeleton
        stand = self.stand
        pose = list(stand)
        pelvis_position = stand[s.pelvis][0]
        torso = qmul(yaw(sway), pitch(torso_pitch))
        upper = {s.top, s.pelvis, s.head, *s.spine} | self.carried
        for chain in s.arms.values():
            upper.update(chain)
        offset = sub(pelvis, pelvis_position)
        for i, value in rigid(stand, upper, pelvis_position, torso, offset).items():
            pose[i] = value
        for side, sign in (('L', 1.0), ('R', -1.0)):
            chain = s.legs[side]
            bend = leg_bend[0 if side == 'L' else 1]
            hip_stand = stand[chain[0]][0]
            hip = add(pelvis, qrot(torso, sub(hip_stand, pelvis_position)))
            leg_rotation = qmul(yaw(sign * (spread + 0.35 * bend) + sway), pitch(math.radians(88)))
            for i, value in rigid(stand, chain, hip_stand, leg_rotation, sub(hip, hip_stand)).items():
                pose[i] = value
            if bend > 0:
                # The knee bends out to the side and the foot comes up beside it (a frog kick).
                foot = chain[2] if len(chain) > 2 else chain[1]
                foot_position = pose[foot][0]
                pulled = add(add(hip, scale(sub(foot_position, hip), 1 - 0.35 * bend)), (0, sign * 1.6 * bend, 0))
                pulled = (pulled[0], pulled[1], max(pulled[2], 0.4))
                moved = sub(pulled, foot_position)
                for j in chain[chain.index(foot):]:
                    pose[j] = (add(pose[j][0], moved), pose[j][1])
                if len(chain) > 2:
                    knee = add(scale(add(hip, pulled), 0.5), (0.6 * bend, sign * 2.2 * bend, 0.3 * bend))
                    pose[chain[1]] = (knee, pose[chain[1]][1])
                self.aim_chain(pose, chain)
        # The head looks ahead.
        pose[s.head] = (pose[s.head][0], qnorm(qmul(qmul(yaw(head_turn), pitch(-head_lift)), pose[s.head][1])))
        # The weapon and the hands: the aim pose's, moved so that the right shoulder holds the weapon as standing.
        right_shoulder = s.arms['R'][1] if s.biped else s.arms['R'][0]
        weapon_offset = add(add(sub(pose[right_shoulder][0], self.aim[right_shoulder][0]), weapon_shift), (0, 0, 0.2))
        turn = weapon_turn if weapon_turn is not None else IDENTITY
        grip = add(self.aim[s.arms['R'][-1]][0], weapon_offset)
        for i in self.weapon:
            moved = add(self.aim[i][0], weapon_offset)
            pose[i] = (add(grip, qrot(turn, sub(moved, grip))), qnorm(qmul(turn, self.aim[i][1])))
        for side in ('L', 'R'):
            chain = s.arms[side]
            first = 1 if s.biped and len(chain) > 3 else 0  # the biped's clavicle stays on the chest
            reach = (arm_reach[0 if side == 'L' else 1], 0.0, 0.0)
            for j in chain[first + 1:]:
                moved = add(add(self.aim[j][0], weapon_offset), reach)
                pose[j] = (add(grip, qrot(turn, sub(moved, grip))), qnorm(qmul(turn, self.aim[j][1])))
            self.aim_chain(pose, chain[first:])
        self.follow_attached(pose, stand)
        self.keep_above_ground(pose)
        return pose

    def kneeling(self):
        """Half way down: on one knee, the chest bent forward, the weapon held before it."""
        s = self.skeleton
        stand = self.stand
        pose = list(stand)
        pelvis_position = stand[s.pelvis][0]
        drop = (0.6, 0.0, -pelvis_position[2] * 0.45)
        torso = pitch(math.radians(35))
        upper = {s.top, s.pelvis, s.head, *s.spine} | self.carried | self.weapon
        for chain in s.arms.values():
            upper.update(chain)
        for i, value in rigid(stand, upper, pelvis_position, torso, drop).items():
            pose[i] = value
        for side, sign in (('L', 1.0), ('R', -1.0)):
            chain = s.legs[side]
            hip = add(add(pelvis_position, drop), qrot(torso, sub(stand[chain[0]][0], pelvis_position)))
            pose[chain[0]] = (hip, pose[chain[0]][1])
            if side == 'L':  # the front leg: its foot flat before the hip, the knee up
                knee = (hip[0] + 2.2, hip[1] + 0.3, 2.9)
                foot = (hip[0] + 1.9, hip[1] + 0.4, 0.5)
            else:  # the back leg: the knee on the ground, the foot behind
                knee = (hip[0] - 0.4, hip[1] - 0.3, 0.5)
                foot = (hip[0] - 3.6, hip[1] - 0.3, 0.5)
            if len(chain) > 2:
                pose[chain[1]] = (knee, pose[chain[1]][1])
                rest = chain[2:]
                target = foot
            else:
                rest = chain[1:]
                target = foot if side == 'L' else knee
            moved = sub(target, pose[rest[0]][0])
            for j in rest:
                pose[j] = (add(pose[j][0], moved), pose[j][1])
            self.aim_chain(pose, chain)
        self.follow_attached(pose, stand)
        self.keep_above_ground(pose)
        return pose

    def dead(self):
        """Lying still, the head down, the arms slack, the weapon fallen on its side by the right hand."""
        return self.lying(torso_pitch=math.radians(90), head_lift=math.radians(-5), pelvis=(-2.2, 0.0, 0.9),
                          spread=0.2, weapon_shift=(-0.5, -0.8, -1.4), arm_reach=(1.0, -0.5),
                          weapon_turn=roll(math.radians(-80)))

    # ---- clips ---------------------------------------------------------------------------------------------------
    @staticmethod
    def blend(a, b, t):
        return [(lerp(pa[0], pb[0], t), slerp(pa[1], pb[1], t)) for pa, pb in zip(a, b)]

    def through(self, keys, frames):
        """A clip through key poses [(time 0..1, pose)], eased between keys."""
        out = []
        for f in range(frames):
            t = f / (frames - 1)
            for (t0, p0), (t1, p1) in zip(keys, keys[1:]):
                if t0 <= t <= t1:
                    out.append(self.blend(p0, p1, ease((t - t0) / (t1 - t0))))
                    break
        return out

    def get_down(self):
        return self.through([(0.0, list(self.stand)), (0.45, self.kneeling()), (1.0, self.lying())], 22)

    def get_up(self):
        return list(reversed(self.get_down()))

    def idle(self):
        frames = 60
        out = []
        for f in range(frames):
            phase = 2 * math.pi * f / (frames - 1)
            out.append(self.lying(torso_pitch=math.radians(80 + 1.2 * math.sin(phase)),
                                  head_turn=math.radians(6) * math.sin(phase)))
        return out

    def crawl(self):
        frames = 40
        out = []
        for f in range(frames):
            phase = 2 * math.pi * f / (frames - 1)
            left = 0.5 + 0.5 * math.sin(phase)
            right = 0.5 - 0.5 * math.sin(phase)
            out.append(self.lying(torso_pitch=math.radians(84), head_lift=math.radians(58),
                                  sway=math.radians(7) * math.sin(phase), weapon_shift=(0.9 * math.sin(phase), 0.0, -0.2),
                                  arm_reach=(1.4 * left - 0.7, 1.4 * right - 0.7), leg_bend=(right, left)))
        return out

    def aim_and_fire(self):
        out = []
        for f in range(max(self.aim_frames, 6)):
            kick = max(0.0, 1.0 - f / 3.0) if f > 0 else 0.0
            out.append(self.lying(weapon_shift=(-0.5 * kick, 0.0, 0.15 * kick), torso_pitch=math.radians(80 - 2 * kick)))
        return out

    def die(self):
        jolt = self.lying(torso_pitch=math.radians(72), head_lift=math.radians(80), weapon_shift=(-0.6, 0.0, 0.5))
        frames = self.through([(0.0, self.lying()), (0.18, jolt), (0.6, self.dead()), (1.0, self.dead())], 60)
        return frames + [frames[-1]] * 90

    def write(self, poses, out_dir, name):
        rotations = {}
        translations = {}
        for pose in poses:
            r, t = self.skeleton.hierarchy.channels(pose)
            for i in r:
                if i == 0:
                    continue
                q = r[i]
                if i in rotations and dot(rotations[i][-1], q) < 0:
                    q = tuple(-x for x in q)
                rotations.setdefault(i, []).append(q)
                translations.setdefault(i, []).append(t[i])
        path = os.path.join(out_dir, name.lower() + '.w3d')
        write_animation(path, name.upper(), self.skeleton.hierarchy.name, rotations, translations)
        return path

    def write_all(self, out_dir, prefix):
        clips = {'dn': self.get_down(), 'up': self.get_up(), 'id': self.idle(), 'cr': self.crawl(),
                 'at': self.aim_and_fire(), 'dt': self.die()}
        return [(self.write(poses, out_dir, prefix + '_' + suffix), len(poses)) for suffix, poses in clips.items()]


def main(argv):
    if len(argv) != 6:
        sys.stderr.write(__doc__)
        return 2
    skeleton_path, stand_path, aim_path, out_dir, prefix = argv[1:]
    os.makedirs(out_dir, exist_ok=True)
    for path, frames in ProneMaker(skeleton_path, stand_path, aim_path).write_all(out_dir, prefix):
        print(path, frames, 'frames')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
