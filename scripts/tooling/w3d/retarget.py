#!/usr/bin/env python3
"""Retarget a motion capture (an Xsens MVNX file, or a dance taken from a video by video_capture.py) onto a Generals infantry W3D skeleton and write a W3D animation.

Captures are not in this repository, nor are the clips made from them. Xsens' free "PSY Gangnam Style" download
(https://www.xsens.com/hubfs/Downloads/Data/Gangnam%20Style.zip, its .mvnx: 240 Hz, 31 s) is a performer's version
whose tempo does not follow the song: the dance for the song is taken from the music video with video_capture.py
instead, cut into a loop on the song's measured beat (132.0 bpm). A video capture's loop keeps its timing when --fps
is the capture's own frame rate.

    retarget.py <capture.mvnx|capture.npz> <SKL.w3d> <out dir> <anim name> [--pose <EA anim.w3d>] [--fps 30]
                [--start s] [--end s] [--drift s] [--speed k] [--keep-travel] [--bury-props]

Two rigs are known: the 3ds Max Biped (heroes, civilians, workers: PELVIS, SPINE, SPINE1, NECK, HEAD, CLAVICLE,
UPPERARM, FOREARM, HAND, THIGH, CALF, FOOT, TOE0) and the plain infantry rig (Ranger, Red Guard, Rebel: the root is the
pelvis, SPINE1, HEAD, UPPERA (upper arm), HAND (forearm with the hand), THIGH, FOOT (shin with the foot)).

World-space rotation transfer: every mapped bone takes its capture segment's rotation since the capture's T-pose,
applied to the bone's own T-pose (its bind pose with the bone's direction turned to the capture segment's). The pelvis
position becomes the root's translation (scaled by the pelvis heights); its slow horizontal drift (moving average over
--drift seconds) is removed so the dancer stays on his spot and only the steps remain.

Props (a rifle, a bomb pack: pivots hanging off the root, skinned to the weapon bone) keep, relative to the nearest body
bone, where they are in --pose (an EA animation of this skeleton, like its _STA stand): a rifle stays in the hand.
--bury-props puts them under the ground instead (the soldier dances without his weapon).
"""
import argparse
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mvnx  # noqa: E402
import w3dlib as w  # noqa: E402

# Bone part (after the skeleton's prefix; names are cut to 16 characters in the file, so a prefix of the part) ->
# capture segment, and the child segment the bone points to (None: the bind pose is the T-pose as it is).
BIPED = [
    ('PELVIS', 'Pelvis', None),
    ('SPINE', 'L3', 'T8'),
    ('SPINE1', 'T8', 'Neck'),
    ('NECK', 'Neck', 'Head'),
    ('HEAD', 'Head', None),
    ('L CLAV', 'LeftShoulder', 'LeftUpperArm'),
    ('L UPPE', 'LeftUpperArm', 'LeftForeArm'),
    ('L FORE', 'LeftForeArm', 'LeftHand'),
    ('L HAND', 'LeftHand', None),
    ('L THIG', 'LeftUpperLeg', 'LeftLowerLeg'),
    ('L CALF', 'LeftLowerLeg', 'LeftFoot'),
    ('L FOOT', 'LeftFoot', None),
    ('L TOE', 'LeftToe', None),
    ('R CLAV', 'RightShoulder', 'RightUpperArm'),
    ('R UPPE', 'RightUpperArm', 'RightForeArm'),
    ('R FORE', 'RightForeArm', 'RightHand'),
    ('R HAND', 'RightHand', None),
    ('R THIG', 'RightUpperLeg', 'RightLowerLeg'),
    ('R CALF', 'RightLowerLeg', 'RightFoot'),
    ('R FOOT', 'RightFoot', None),
    ('R TOE', 'RightToe', None),
]
PLAIN = [
    ('', 'Pelvis', None),
    ('SPINE1', 'T8', 'Neck'),
    ('HEAD', 'Head', None),
    ('L UPPE', 'LeftUpperArm', 'LeftForeArm'),
    ('L HAND', 'LeftForeArm', 'LeftHand'),
    ('L THIG', 'LeftUpperLeg', 'LeftLowerLeg'),
    ('L FOOT', 'LeftLowerLeg', 'LeftFoot'),
    ('R UPPE', 'RightUpperArm', 'RightForeArm'),
    ('R HAND', 'RightForeArm', 'RightHand'),
    ('R THIG', 'RightUpperLeg', 'RightLowerLeg'),
    ('R FOOT', 'RightLowerLeg', 'RightFoot'),
]
EXACT = ('', 'PELVIS', 'SPINE', 'SPINE1', 'NECK', 'HEAD')


def find_bones(hierarchy):
    """[(pivot, segment, child segment)], the pivot that carries the translation, and the body prefix."""
    names = [p[0] for p in hierarchy.pivots]
    prefix = None
    for name in names:
        if name.endswith(' HEAD'):
            prefix = name[:-len(' HEAD')]
    if prefix is None:
        raise SystemExit('no "<prefix> HEAD" bone in %s' % hierarchy.name)
    rig = BIPED if (prefix + ' PELVIS') in names else PLAIN
    bones = []
    for part, segment, child in rig:
        for i, name in enumerate(names):
            if part == '':
                hit = name == prefix
            elif not name.startswith(prefix + ' '):
                hit = False
            else:
                rest = name[len(prefix) + 1:]
                hit = rest == part if part in EXACT else rest.startswith(part)
            if hit:
                bones.append((i, segment, child))
                break
        else:
            print('no bone for', part)
    root = bones[0][0] if rig is PLAIN else hierarchy.pivots[bones[0][0]][1]
    return bones, root, 'biped' if rig is BIPED else 'plain'


def yaw_quaternion(angle):
    return np.array([0.0, 0.0, np.sin(angle / 2), np.cos(angle / 2)])


def forward_kinematics(hierarchy, world_rotations, local_translations):
    """World positions and rotations of every pivot: world_rotations override pivots (by index), the rest follow
    their base pose; local_translations are animation translations in the pivot's base frame."""
    positions = []
    rotations = []
    for i, (name, parent, tr, q) in enumerate(hierarchy.pivots):
        parent_position = positions[parent] if parent >= 0 else np.zeros(3)
        parent_rotation = rotations[parent] if parent >= 0 else np.array([0, 0, 0, 1.0])
        base_rotation = w.qnorm(w.qmul(parent_rotation, q))
        offset = tr + (w.qrot(q, local_translations[i]) if i in local_translations else 0)
        positions.append(parent_position + w.qrot(parent_rotation, offset))
        rotations.append(world_rotations.get(i, base_rotation))
    return positions, rotations


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('capture')
    parser.add_argument('skeleton')
    parser.add_argument('out_dir')
    parser.add_argument('name')
    parser.add_argument('--pose')
    parser.add_argument('--fps', type=int, default=30)
    parser.add_argument('--start', type=float, default=0.0)
    parser.add_argument('--end', type=float, default=1e9)
    parser.add_argument('--drift', type=float, default=1.5)
    parser.add_argument('--speed', type=float, default=1.0)
    parser.add_argument('--keep-travel', action='store_true')
    parser.add_argument('--bury-props', action='store_true')
    args = parser.parse_args()

    capture = mvnx.load(args.capture)
    hierarchy = w.Hierarchy(args.skeleton)
    bones, root, rig = find_bones(hierarchy)
    mapped = {i for i, s, c in bones}
    bind_pos, bind_rot = hierarchy.world()
    tpose_rot, tpose_pos = capture.tpose
    seg = capture.index

    total = len(capture.orientations)
    times = np.arange(args.start, min(args.end, total / capture.frame_rate), args.speed / args.fps)
    sample = np.minimum((times * capture.frame_rate).round().astype(int), total - 1)
    orient = capture.orientations[sample]
    pos = capture.positions[sample]

    # The unit faces +X. The capture's average heading is turned to +X; its turns during the dance stay.
    forward = np.array([w.qrot(q, [1, 0, 0]) for q in orient[:, seg['Pelvis']]])
    mean_heading = np.arctan2(forward[:, 1].mean(), forward[:, 0].mean())
    turn = yaw_quaternion(-mean_heading)

    tpose_world = {}
    for i, segment, child in bones:
        r = bind_rot[i]
        if child is not None:
            target_direction = tpose_pos[seg[child]] - tpose_pos[seg[segment]]
            r = w.qnorm(w.qmul(w.qbetween(w.qrot(r, [1, 0, 0]), target_direction), r))
        tpose_world[i] = r

    pelvis_pivot = bones[0][0]
    scale = (bind_pos[pelvis_pivot][2]) / tpose_pos[seg['Pelvis']][2]
    pelvis_track = np.array([w.qrot(turn, p) for p in pos[:, seg['Pelvis']]])
    pelvis_track -= tpose_pos[seg['Pelvis']] * [0, 0, 1]
    if not args.keep_travel:
        window = max(1, int(args.drift * args.fps))
        kernel = np.ones(window) / window
        for axis in range(2):
            padded = np.pad(pelvis_track[:, axis], (window, window), mode='edge')
            pelvis_track[:, axis] -= np.convolve(padded, kernel, mode='same')[window:-window]
    pelvis_track *= scale
    # The root's translation channel is in its base frame.
    root_base_world = w.qnorm(w.qmul(bind_rot[hierarchy.pivots[root][1]], hierarchy.pivots[root][3])) \
        if hierarchy.pivots[root][1] >= 0 else hierarchy.pivots[root][3]
    root_track = np.array([w.qrot(w.qconj(root_base_world), p) for p in pelvis_track])

    # Props: pivots off the body (their parent is not a body bone and they are not on the path to it).
    body_path = set()
    for i in mapped:
        j = i
        while j >= 0:
            body_path.add(j)
            j = hierarchy.pivots[j][1]
    props = [i for i, p in enumerate(hierarchy.pivots) if i not in body_path and p[1] in body_path and p[1] not in mapped]
    prop_anchor = {}
    if props and args.pose:
        pose_rot, pose_tr = w.read_animation_frame(args.pose, 0)
        pose_pos, pose_world = hierarchy.world(pose_rot, pose_tr)
        for i in props:
            anchor = min(mapped, key=lambda b: np.linalg.norm(pose_pos[b] - pose_pos[i]))
            relative_rotation = w.qmul(w.qconj(pose_world[anchor]), pose_world[i])
            relative_position = w.qrot(w.qconj(pose_world[anchor]), pose_pos[i] - pose_pos[anchor])
            prop_anchor[i] = (anchor, relative_rotation, relative_position)
        print('props', {hierarchy.pivots[i][0]: hierarchy.pivots[a][0] for i, (a, r, p) in prop_anchor.items()})

    frames = len(sample)
    rotations = {i: np.zeros((frames, 4)) for i in list(mapped) + list(prop_anchor)}
    translations = {root: root_track}
    for i in prop_anchor:
        translations[i] = np.zeros((frames, 3))
    if args.bury_props:
        for i in props:
            translations[i] = np.tile([0.0, 0.0, -200.0], (frames, 1))
    for f in range(frames):
        world = {}
        for i, segment, child in bones:
            delta = w.qmul(orient[f, seg[segment]], w.qconj(tpose_rot[seg[segment]]))
            delta = w.qmul(turn, delta)
            world[i] = w.qnorm(w.qmul(delta, tpose_world[i]))
        positions, world_rotations = forward_kinematics(hierarchy, world, {root: root_track[f]})
        for i in prop_anchor:
            anchor, relative_rotation, relative_position = prop_anchor[i]
            world[i] = w.qnorm(w.qmul(world_rotations[anchor], relative_rotation))
            target = positions[anchor] + w.qrot(world_rotations[anchor], relative_position)
            name, parent, tr, q = hierarchy.pivots[i]
            local = w.qrot(w.qconj(world_rotations[parent]), target - positions[parent]) - tr
            if not args.bury_props:
                translations[i][f] = w.qrot(w.qconj(q), local)
        for i in rotations:
            name, parent, tr, q = hierarchy.pivots[i]
            base = w.qnorm(w.qmul(world_rotations[parent], q))
            local = w.qnorm(w.qmul(w.qconj(base), world[i]))
            if f > 0 and np.dot(local, rotations[i][f - 1]) < 0:
                local = -local
            rotations[i][f] = local
    os.makedirs(args.out_dir, exist_ok=True)
    out = os.path.join(args.out_dir, args.name + '.W3D')
    w.write_animation(out, args.name, hierarchy.name, args.fps, rotations, translations)
    print('wrote', out, rig, frames, 'frames', 'scale %.2f' % scale, 'heading %.1f deg' % np.degrees(mean_heading))


if __name__ == '__main__':
    main()
