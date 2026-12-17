#!/usr/bin/env python3
"""Make a map's animation clip from a W3D animation (END @feature fnc12 17/12/2026): a map ships its own clips
(<map folder>/art/w3d/<clip>.w3d, packed into the END map, end_map::MapAssetFileName), and the game finds
"<skeleton>.<clip>" in them while the map is loaded.

    clip.py <in.w3d> <out dir> <clip> [--frames first:last] [--hold N] [--fps F]

Writes <out dir>/<clip>.w3d: the animation of <in.w3d> (an uncompressed one, as the game's infantry clips are) named
<clip> (lowercase letters, digits and '_', at most 15: the W3D name field), for the same skeleton.
--frames first:last keeps those frames (last < first plays them backwards), --hold N repeats the last frame N more
times (a pose to stay in), --fps sets the frame rate.
"""
import argparse
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import w3dlib as w  # noqa: E402


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('source')
    parser.add_argument('out_dir')
    parser.add_argument('clip')
    parser.add_argument('--frames')
    parser.add_argument('--hold', type=int, default=0)
    parser.add_argument('--fps', type=int)
    args = parser.parse_args()
    if not re.fullmatch(r'[a-z0-9_]{1,15}', args.clip):
        sys.exit('a clip name is 1 to 15 of a-z, 0-9, _: %s' % args.clip)
    animation = w.Animation.read(args.source)
    if args.frames:
        first, last = (int(v) for v in args.frames.split(':'))
        animation = animation.frame_range(first, last)
    if args.hold > 0:
        index = list(range(animation.frames)) + [animation.frames - 1] * args.hold
        animation = w.Animation(animation.name, animation.hierarchy_name, animation.frame_rate, len(index),
                                {p: v[index] for p, v in animation.rotations.items()},
                                {p: v[index] for p, v in animation.translations.items()})
    if args.fps:
        animation.frame_rate = args.fps
    animation.name = args.clip.upper()
    os.makedirs(args.out_dir, exist_ok=True)
    out = os.path.join(args.out_dir, args.clip + '.w3d')
    animation.write(out)
    print('wrote %s: %s.%s, %d frames at %d fps' % (out, animation.hierarchy_name, args.clip, animation.frames,
                                                    animation.frame_rate))


if __name__ == '__main__':
    main()
