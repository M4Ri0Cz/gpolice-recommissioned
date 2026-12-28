"""Display-only grid. All intervals are anchored at the map origin."""
import math
import numpy as np
from navigation import UNIT


def spacing(snap, zoom, minimum=4.5):
    step = snap or 2048
    while step * zoom < minimum:
        step *= 2
    return step


def projected_grid(matrix, width, height, plane, snap):
    """Return screen segments for the XZ plane in successive depth bands."""
    if min(width, height) <= 0:
        return
    m = np.asarray(matrix, dtype=float)
    # Inverse projection gives the four corner rays, from near to far.
    corners = np.array([[x, y, z, 1.] for z in (-1, 1)
                        for x, y in ((-1,-1), (1,-1), (1,1), (-1,1))])
    try:
        world = corners @ np.linalg.inv(m).T
    except np.linalg.LinAlgError:
        return
    if not np.all(world[:, 3] > 0):
        return
    world = world[:, :3] / world[:, 3:]
    depth = world @ m[3, :3] + m[3, 3]
    near, far = depth[0], depth[4]
    if not 0 < near < far:
        return
    rays = (world[4:] - world[:4]) / (far - near)
    eye = world[0] - near * rays[0]
    altitude = abs(eye[1] - plane / UNIT)
    if altitude < 1e-8:
        return
    focal = min(width*np.linalg.norm(m[0,:3]), height*np.linalg.norm(m[1,:3])) / 2
    if not focal > 0:
        return
    # Intersect each truncated frustum's twelve edges with the plane.
    edges = [1,2,3,0,5,6,7,4,4,5,6,7]
    start = near
    while start < far:
        end = min(start * 2, far)
        a = np.vstack((eye + rays*start, eye + rays*end, eye + rays*start))
        b = a[edges]
        start = end
        cut = (a[:,1] < plane/UNIT) != (b[:,1] < plane/UNIT)
        if cut.sum() < 3:
            continue
        a, b = a[cut], b[cut]
        points = a + (b-a)*((plane/UNIT-a[:,1])/(b[:,1]-a[:,1]))[:,None]
        # Account for foreshortening towards the horizon.
        distance = (points @ m[3, :3] + m[3, 3]).max()
        step = spacing(snap, focal / (distance*UNIT) * min(1., 2*altitude/distance), minimum=9)
        p = points[:, [0,2]] * UNIT
        delta = p - p.mean(axis=0)
        p = p[np.argsort(np.arctan2(delta[:,1], delta[:,0]))]
        q = np.roll(p, -1, axis=0)
        for axis in (0, 1):
            lo, hi = math.ceil(p[:,axis].min()/step), math.floor(p[:,axis].max()/step)
            if hi < lo:
                continue
            indices = np.arange(lo, hi+1)
            values = indices[:,None]*step
            u, v = p[:,axis], q[:,axis]
            valid = (values >= np.minimum(u,v)) & (values <= np.maximum(u,v)) & (u != v)
            t = (values-u)/np.where(u == v, 1, v-u)
            hits = p[:,1-axis] + t*(q[:,1-axis]-p[:,1-axis])
            keep = valid.any(axis=1)
            ends = np.where(valid, hits, np.inf).min(axis=1), np.where(valid, hits, -np.inf).max(axis=1)
            xyz = np.ones((len(indices), 2, 4))
            xyz[:,:,axis*2] = values/UNIT
            xyz[:,:,2-axis*2] = np.stack(ends, axis=1)/UNIT
            xyz[:,:,1] = plane/UNIT
            clip = xyz[keep] @ m.T
            xy = clip[:,:,:2]/clip[:,:,3:]
            screen = (xy * [1,-1] + 1) * [width/2,height/2]
            for major in (False, True):
                yield major, screen[(indices[keep] % 4 == 0) == major].reshape(-1,4)
