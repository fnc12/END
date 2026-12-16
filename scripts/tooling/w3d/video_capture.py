#!/usr/bin/env python3
"""A dance from a video, for retarget.py: MediaPipe poses of one dancer, cut into a loop locked to the song's beat.

    video_capture.py poses <video> <pose_landmarker.task> <start s> <end s> <out poses.npz> [--pick center|largest]
    video_capture.py cycle <poses.npz> <out capture.npz> --bpm 132 --first-beat 0.405 --from-beat 172.3 --beats 4
                     [--fps 33] [--blend 0.25] [--cutoff 5] [--mirror]

poses: MediaPipe's PoseLandmarker (the Tasks API; the model file is Google's pose_landmarker_heavy.task) on every frame
of [start, end] of the video (one camera shot: find the shots first, PySceneDetect or ffmpeg's scdet). Several people
may be in the frame; the dancer is the tallest one near the middle, and stays the one closest to where he was.
Writes the frame times, the image landmarks (x, y, visibility) and the world landmarks (metres, origin between the hips).

cycle: the song's beat grid is beat k at first-beat + k * 60 / bpm (measure it from the audio, e.g. librosa's onset
strength against a comb of periods, and check it against the dancer's steps). The loop is [from-beat, from-beat + beats]
of the shot, resampled so that its last frame is its first one again (the engine loops a W3D animation over
frames 0..N-1 with frame N-1 == frame 0): --fps is chosen so the loop lasts exactly the beats (4 beats at 132 bpm are
60 frames at 33 fps; the tool picks the frame count, the period is (N - 1) / fps). The first --blend beats are blended
with what follows the loop's end in the video, so the loop has no jump. Landmarks are low-passed (--cutoff Hz,
zero phase) first. --mirror swaps left and right (a dancer filmed from the front, mirrored).

The capture is written in the segment convention of an Xsens MVNX file (X forward, Y left, Z up; segments Pelvis, L3,
T8, Neck, Head, Left/Right Shoulder, UpperArm, ForeArm, Hand, UpperLeg, LowerLeg, Foot, Toe; orientations relative
to a T-pose, which is the identity here; the pelvis position over the lowest foot point), so retarget.py takes it
like an MVNX file: retarget.py capture.npz <SKL.w3d> <out dir> <name> --fps <the same fps>.
"""
import argparse
import sys

import numpy as np

# MediaPipe pose landmark indices.
NOSE = 0
LEFT_EAR = 7
RIGHT_EAR = 8
LEFT_SHOULDER = 11
RIGHT_SHOULDER = 12
LEFT_ELBOW = 13
RIGHT_ELBOW = 14
LEFT_WRIST = 15
RIGHT_WRIST = 16
LEFT_PINKY = 17
RIGHT_PINKY = 18
LEFT_INDEX = 19
RIGHT_INDEX = 20
LEFT_HIP = 23
RIGHT_HIP = 24
LEFT_KNEE = 25
RIGHT_KNEE = 26
LEFT_ANKLE = 27
RIGHT_ANKLE = 28
LEFT_HEEL = 29
RIGHT_HEEL = 30
LEFT_FOOT_INDEX = 31
RIGHT_FOOT_INDEX = 32
MIRROR = [0, 4, 5, 6, 1, 2, 3, 8, 7, 10, 9, 12, 11, 14, 13, 16, 15, 18, 17, 20, 19, 22, 21, 24, 23, 26, 25, 28, 27, 30,
          29, 32, 31]

SEGMENTS = ['Pelvis', 'L3', 'T8', 'Neck', 'Head', 'RightShoulder', 'RightUpperArm', 'RightForeArm', 'RightHand',
            'LeftShoulder', 'LeftUpperArm', 'LeftForeArm', 'LeftHand', 'RightUpperLeg', 'RightLowerLeg', 'RightFoot',
            'RightToe', 'LeftUpperLeg', 'LeftLowerLeg', 'LeftFoot', 'LeftToe']


def detect_poses(args):
    import cv2
    import mediapipe as mp
    from mediapipe.tasks.python import BaseOptions, vision

    options = vision.PoseLandmarkerOptions(base_options=BaseOptions(model_asset_path=args.model),
                                           running_mode=vision.RunningMode.VIDEO, num_poses=4,
                                           min_pose_detection_confidence=0.4, min_tracking_confidence=0.4)
    landmarker = vision.PoseLandmarker.create_from_options(options)
    capture = cv2.VideoCapture(args.video)
    fps = capture.get(cv2.CAP_PROP_FPS)
    first = int(round(args.start * fps))
    last = int(round(args.end * fps))
    capture.set(cv2.CAP_PROP_POS_FRAMES, first)
    times = []
    image_landmarks = []
    world_landmarks = []
    previous_center = None
    for frame_index in range(first, last + 1):
        ok, frame = capture.read()
        if not ok:
            break
        time = frame_index / fps
        image = mp.Image(image_format=mp.ImageFormat.SRGB, data=cv2.cvtColor(frame, cv2.COLOR_BGR2RGB))
        result = landmarker.detect_for_video(image, int(time * 1000))
        best = None
        for person, landmarks in enumerate(result.pose_landmarks):
            points = np.array([[p.x, p.y, p.visibility] for p in landmarks])
            height = points[:, 1].max() - points[:, 1].min()
            center = points[[LEFT_HIP, RIGHT_HIP], 0].mean()
            score = height if args.pick == 'largest' else height - 0.6 * abs(center - 0.5)
            if previous_center is not None:
                score -= 2.0 * abs(center - previous_center)
            if best is None or score > best[0]:
                best = (score, person, points, center)
        times.append(time)
        if best is None:
            image_landmarks.append(np.full((33, 3), np.nan))
            world_landmarks.append(np.full((33, 3), np.nan))
            continue
        _, person, points, previous_center = best
        image_landmarks.append(points)
        world_landmarks.append(np.array([[p.x, p.y, p.z] for p in result.pose_world_landmarks[person]]))
    landmarker.close()
    np.savez(args.out, times=np.array(times), image=np.array(image_landmarks), world=np.array(world_landmarks),
             fps=fps)
    found = np.mean(~np.isnan(np.array(image_landmarks)[:, 0, 0]))
    print('%d frames, dancer found in %.0f%%' % (len(times), 100 * found))


def normalized(vectors):
    return vectors / np.linalg.norm(vectors, axis=-1, keepdims=True)


def frames_from(primary, secondary):
    """Rotation matrices (n, 3, 3) whose columns are primary, secondary made orthogonal to it, and their cross."""
    a = normalized(primary)
    s = secondary - (secondary * a).sum(-1, keepdims=True) * a
    s = normalized(s)
    return np.stack([a, s, np.cross(a, s)], axis=-1)


def quaternions(matrices):
    """Rotation matrices (n, 3, 3) -> quaternions (n, 4) x y z w."""
    out = []
    for m in matrices:
        trace = np.trace(m)
        if trace > 0:
            s = 2.0 * np.sqrt(trace + 1.0)
            q = [(m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s, (m[1, 0] - m[0, 1]) / s, 0.25 * s]
        elif m[0, 0] > m[1, 1] and m[0, 0] > m[2, 2]:
            s = 2.0 * np.sqrt(1.0 + m[0, 0] - m[1, 1] - m[2, 2])
            q = [0.25 * s, (m[0, 1] + m[1, 0]) / s, (m[0, 2] + m[2, 0]) / s, (m[2, 1] - m[1, 2]) / s]
        elif m[1, 1] > m[2, 2]:
            s = 2.0 * np.sqrt(1.0 + m[1, 1] - m[0, 0] - m[2, 2])
            q = [(m[0, 1] + m[1, 0]) / s, 0.25 * s, (m[1, 2] + m[2, 1]) / s, (m[0, 2] - m[2, 0]) / s]
        else:
            s = 2.0 * np.sqrt(1.0 + m[2, 2] - m[0, 0] - m[1, 1])
            q = [(m[0, 2] + m[2, 0]) / s, (m[1, 2] + m[2, 1]) / s, 0.25 * s, (m[1, 0] - m[0, 1]) / s]
        q = np.array(q)
        if out and np.dot(q, out[-1]) < 0:
            q = -q
        out.append(q / np.linalg.norm(q))
    return np.array(out)


def segments_from_landmarks(world):
    """World landmarks (n, 33, 3) in MediaPipe's frame (x right in the image, y down, z away from the camera) ->
    segment orientations (n, segments, 4) and positions (n, segments, 3) in the MVNX frame, and the T-pose."""
    p = np.stack([-world[..., 2], world[..., 0], -world[..., 1]], axis=-1)  # X forward (to the camera), Y left, Z up
    n = len(p)

    def at(index):
        return p[:, index]

    hips = (at(LEFT_HIP) + at(RIGHT_HIP)) / 2
    shoulders = (at(LEFT_SHOULDER) + at(RIGHT_SHOULDER)) / 2
    ears = (at(LEFT_EAR) + at(RIGHT_EAR)) / 2
    up = shoulders - hips
    left = at(LEFT_HIP) - at(RIGHT_HIP)
    shoulder_left = at(LEFT_SHOULDER) - at(RIGHT_SHOULDER)
    forward = normalized(np.cross(normalized(shoulder_left), normalized(up)))
    x = np.array([1.0, 0, 0])
    y = np.array([0, 1.0, 0])
    z = np.array([0, 0, 1.0])

    def tile(v):
        return np.tile(v, (n, 1))

    # segment: (primary now, secondary now, primary in the T-pose, secondary in the T-pose)
    spec = {
        'Pelvis': (left, up, y, z),
        'L3': (up, left, z, y),
        'T8': (up, shoulder_left, z, y),
        'Neck': (ears - shoulders, shoulder_left, z, y),
        'Head': (at(LEFT_EAR) - at(RIGHT_EAR), ears - shoulders, y, z),
    }
    for side, sign, (s, e, w, pinky, index, h, k, a, heel, toe) in (
            ('Left', 1.0, (LEFT_SHOULDER, LEFT_ELBOW, LEFT_WRIST, LEFT_PINKY, LEFT_INDEX, LEFT_HIP, LEFT_KNEE,
                           LEFT_ANKLE, LEFT_HEEL, LEFT_FOOT_INDEX)),
            ('Right', -1.0, (RIGHT_SHOULDER, RIGHT_ELBOW, RIGHT_WRIST, RIGHT_PINKY, RIGHT_INDEX, RIGHT_HIP, RIGHT_KNEE,
                             RIGHT_ANKLE, RIGHT_HEEL, RIGHT_FOOT_INDEX))):
        out = sign * y
        upper_arm = at(e) - at(s)
        forearm = at(w) - at(e)
        hand_across = at(index) - at(pinky)
        spec[side + 'Shoulder'] = (at(s) - shoulders, up, out, z)
        spec[side + 'UpperArm'] = (upper_arm, normalized(forearm) + 0.35 * forward, out, x)
        spec[side + 'ForeArm'] = (forearm, hand_across, out, x)
        spec[side + 'Hand'] = ((at(index) + at(pinky)) / 2 - at(w), hand_across, out, x)
        spec[side + 'UpperLeg'] = (at(k) - at(h), left, -z, y)
        spec[side + 'LowerLeg'] = (at(a) - at(k), left, -z, y)
        spec[side + 'Foot'] = (at(toe) - at(heel), left, x, y)
        spec[side + 'Toe'] = (at(toe) - at(heel), left, x, y)

    orientations = np.zeros((n, len(SEGMENTS), 4))
    for i, name in enumerate(SEGMENTS):
        primary, secondary, tpose_primary, tpose_secondary = spec[name]
        now = frames_from(primary, secondary)
        tpose = frames_from(tile(tpose_primary), tile(tpose_secondary))[0]
        orientations[:, i] = quaternions(now @ tpose.T)

    # Lengths of the dancer (medians), for the T-pose and the pelvis height.
    def length(i, j):
        return float(np.median(np.linalg.norm(at(i) - at(j), axis=-1)))

    thigh = (length(LEFT_HIP, LEFT_KNEE) + length(RIGHT_HIP, RIGHT_KNEE)) / 2
    shin = (length(LEFT_KNEE, LEFT_ANKLE) + length(RIGHT_KNEE, RIGHT_ANKLE)) / 2
    ankle_height = 0.08
    standing_pelvis = thigh + shin + ankle_height
    torso = float(np.median(np.linalg.norm(up, axis=-1)))
    neck = float(np.median(np.linalg.norm(ears - shoulders, axis=-1)))
    half_shoulders = float(np.median(np.linalg.norm(shoulder_left, axis=-1))) / 2
    half_hips = float(np.median(np.linalg.norm(left, axis=-1))) / 2
    upper = (length(LEFT_SHOULDER, LEFT_ELBOW) + length(RIGHT_SHOULDER, RIGHT_ELBOW)) / 2
    lower = (length(LEFT_ELBOW, LEFT_WRIST) + length(RIGHT_ELBOW, RIGHT_WRIST)) / 2
    tpose_positions = np.zeros((len(SEGMENTS), 3))
    shoulder_height = standing_pelvis + torso
    places = {
        'Pelvis': (0, 0, standing_pelvis),
        'L3': (0, 0, standing_pelvis + 0.3 * torso),
        'T8': (0, 0, standing_pelvis + 0.65 * torso),
        'Neck': (0, 0, shoulder_height),
        'Head': (0, 0, shoulder_height + neck),
    }
    for side, sign in (('Left', 1.0), ('Right', -1.0)):
        places[side + 'Shoulder'] = (0, sign * 0.3 * half_shoulders, shoulder_height - 0.03)
        places[side + 'UpperArm'] = (0, sign * half_shoulders, shoulder_height - 0.03)
        places[side + 'ForeArm'] = (0, sign * (half_shoulders + upper), shoulder_height - 0.03)
        places[side + 'Hand'] = (0, sign * (half_shoulders + upper + lower), shoulder_height - 0.03)
        places[side + 'UpperLeg'] = (0, sign * half_hips, standing_pelvis)
        places[side + 'LowerLeg'] = (0, sign * half_hips, standing_pelvis - thigh)
        places[side + 'Foot'] = (0, sign * half_hips, ankle_height)
        places[side + 'Toe'] = (0.15, sign * half_hips, 0.02)
    for i, name in enumerate(SEGMENTS):
        tpose_positions[i] = places[name]

    # The pelvis stands over the lowest point of the feet: the dancer's bounce, without the camera's.
    feet = p[:, [LEFT_ANKLE, RIGHT_ANKLE, LEFT_HEEL, RIGHT_HEEL, LEFT_FOOT_INDEX, RIGHT_FOOT_INDEX], 2]
    pelvis_height = (hips[:, 2] - feet.min(axis=1)) + 0.03
    positions = np.zeros((n, len(SEGMENTS), 3))
    positions[:, 0, 2] = pelvis_height
    tpose_orientations = np.tile([0, 0, 0, 1.0], (len(SEGMENTS), 1))
    return orientations, positions, tpose_orientations, tpose_positions


def low_pass(values, fps, cutoff):
    from scipy.signal import butter, filtfilt

    b, a = butter(2, cutoff / (fps / 2))
    flat = values.reshape(len(values), -1)
    good = ~np.isnan(flat).any(axis=1)
    index = np.arange(len(flat))
    filled = np.stack([np.interp(index, index[good], flat[good, c]) for c in range(flat.shape[1])], axis=1)
    return filtfilt(b, a, filled, axis=0).reshape(values.shape)


def make_cycle(args):
    poses = np.load(args.poses)
    times = poses['times']
    world = poses['world']
    if args.mirror:
        world = world[:, MIRROR] * np.array([-1.0, 1.0, 1.0])
    fps_video = float(poses['fps'])
    world = low_pass(world, fps_video, args.cutoff)
    period = 60.0 / args.bpm
    duration = args.beats * period
    frames = int(round(duration * args.fps)) + 1
    if abs((frames - 1) / args.fps - duration) > 0.004 * duration:
        print('warning: %d frames at %d fps last %.4f s, not %.4f s; pick another --fps'
              % (frames, args.fps, (frames - 1) / args.fps, duration))
    start = args.first_beat + args.from_beat * period
    if start < times[0] or start + duration + args.blend * period > times[-1]:
        raise SystemExit('the loop [%.3f, %.3f] s and its blend are not inside the shot [%.3f, %.3f] s'
                         % (start, start + duration + args.blend * period, times[0], times[-1]))

    def sample(at_times):
        flat = world.reshape(len(world), -1)
        return np.stack([np.interp(at_times, times, flat[:, c]) for c in range(flat.shape[1])], axis=1) \
            .reshape(len(at_times), 33, 3)

    phase = np.arange(frames) / (frames - 1) * duration
    own = sample(start + phase)
    after = sample(start + duration + phase)
    weight = np.clip(phase / max(args.blend * period, 1e-6), 0.0, 1.0)[:, None, None]
    weight = weight * weight * (3 - 2 * weight)
    cycle = weight * own + (1 - weight) * after
    cycle[-1] = cycle[0]
    orientations, positions, tpose_orientations, tpose_positions = segments_from_landmarks(cycle)
    np.savez(args.out, frame_rate=args.fps, segments=np.array(SEGMENTS), orientations=orientations,
             positions=positions, tpose_orientations=tpose_orientations, tpose_positions=tpose_positions,
             bpm=args.bpm, beats=args.beats)
    print('%d frames at %d fps = %.4f s = %g beats at %.2f bpm (video %.3f..%.3f s)'
          % (frames, args.fps, (frames - 1) / args.fps, args.beats, args.bpm, start, start + duration))


def main():
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest='command', required=True)
    poses = commands.add_parser('poses')
    poses.add_argument('video')
    poses.add_argument('model')
    poses.add_argument('start', type=float)
    poses.add_argument('end', type=float)
    poses.add_argument('out')
    poses.add_argument('--pick', choices=['center', 'largest'], default='center')
    cycle = commands.add_parser('cycle')
    cycle.add_argument('poses')
    cycle.add_argument('out')
    cycle.add_argument('--bpm', type=float, required=True)
    cycle.add_argument('--first-beat', type=float, required=True)
    cycle.add_argument('--from-beat', type=float, required=True)
    cycle.add_argument('--beats', type=float, default=4)
    cycle.add_argument('--fps', type=int, default=33)
    cycle.add_argument('--blend', type=float, default=0.25)
    cycle.add_argument('--cutoff', type=float, default=5.0)
    cycle.add_argument('--mirror', action='store_true')
    args = parser.parse_args()
    if args.command == 'poses':
        detect_poses(args)
    else:
        make_cycle(args)


if __name__ == '__main__':
    sys.exit(main())
