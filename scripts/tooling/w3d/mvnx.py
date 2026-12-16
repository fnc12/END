"""Reads a capture for retarget.py: an Xsens MVNX file (segment labels, the T-pose frame and the normal frames: global
orientation w x y z, position) or a capture made by video_capture.py (.npz, the same segments and frames)."""
import re
import numpy as np


class Mvnx:
    def __init__(self, path):
        text = open(path, encoding='utf-8').read()
        self.frame_rate = int(re.search(r'frameRate="(\d+)"', text).group(1))
        segments_text = text[text.index('<segments>'):text.index('</segments>')]
        self.segments = re.findall(r'<segment label="([^"]+)" id="\d+"', segments_text)
        self.index = {name: i for i, name in enumerate(self.segments)}
        count = len(self.segments)
        frame_pattern = re.compile(
            r'<frame [^>]*index="(-?\d+)" type="(\w+)">\s*<orientation>([^<]*)</orientation>\s*<position>([^<]*)</position>')
        orientations = []
        positions = []
        self.tpose = None
        for match in frame_pattern.finditer(text):
            o = np.array(match.group(3).split(), dtype=float).reshape(count, 4)  # w x y z
            p = np.array(match.group(4).split(), dtype=float).reshape(count, 3)
            o = o[:, [1, 2, 3, 0]]  # to x y z w
            if match.group(2) == 'tpose':
                self.tpose = (o, p)
            elif match.group(2) == 'normal':
                orientations.append(o)
                positions.append(p)
        self.orientations = np.array(orientations)  # (frames, segments, 4) xyzw
        self.positions = np.array(positions)  # (frames, segments, 3)


class NpzCapture:
    """A capture written by video_capture.py: the attributes of Mvnx."""

    def __init__(self, path):
        data = np.load(path)
        self.frame_rate = int(data['frame_rate'])
        self.segments = [str(name) for name in data['segments']]
        self.index = {name: i for i, name in enumerate(self.segments)}
        self.tpose = (data['tpose_orientations'], data['tpose_positions'])
        self.orientations = data['orientations']
        self.positions = data['positions']


def load(path):
    return NpzCapture(path) if path.lower().endswith('.npz') else Mvnx(path)
