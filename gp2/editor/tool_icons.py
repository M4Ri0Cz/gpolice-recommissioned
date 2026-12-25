"""Scale-independent tool symbols for both workspaces."""

import cairo
import math
from canvas import colour


def draw_tool(cr, name, width, height, fill, outline="#17324c"):
    scale = min(width, height) / 24
    cr.save()
    cr.translate((width - 24 * scale) / 2, (height - 24 * scale) / 2)
    cr.scale(scale, scale)
    cr.set_line_join(cairo.LINE_JOIN_ROUND)
    cr.set_line_cap(cairo.LINE_CAP_ROUND)
    cr.set_line_width(1.45)

    def line(points):
        cr.move_to(*points[0])
        for point in points[1:]:
            cr.line_to(*point)

    def face():
        cr.close_path()
        cr.set_source_rgba(*fill)
        cr.fill_preserve()
        colour(cr, outline)
        cr.stroke()

    if name == "Select":
        line([(4.5, 2), (20.5, 12.8), (13.3, 13.4), (17.1, 20.3), (13.9, 22), (10.1, 15), (5.8, 20)])
        face()

    elif name == "Paint":
        # Flat brush with a wide head and a short, rounded handle.
        cr.translate(12, 12)
        cr.rotate(math.radians(38))
        cr.move_to(-2, -9)
        cr.curve_to(-2, -11.8, 2, -11.8, 2, -9)
        for point in [
            (2, -3),
            (5.8, -3),
            (5.8, 8.3),
            (2.5, 8.3),
            (1.6, 10),
            (-5.8, 10),
            (-5.8, -3),
            (-2, -3),
        ]:
            cr.line_to(*point)
        face()
        line([(-5.3, 0.7), (5.3, 0.7)])
        cr.stroke()

    elif name == "Scenery":
        line([(12, 2), (21, 7), (21, 17), (12, 22), (3, 17), (3, 7)])
        face()
        line([(12, 12), (20.4, 7.4), (20.4, 16.6), (12, 21.3)])
        cr.close_path()
        cr.set_source_rgba(0, 0.14, 0.30, 0.26)
        cr.fill()
        line([(3.4, 7.2), (12, 12), (20.6, 7.2)])
        line([(12, 12), (12, 21.4)])
        colour(cr, outline)
        cr.stroke()

    elif name == "Actor":
        # Top view of a patrol craft, with two outboard engine pods.
        cr.move_to(9.8, 9.6)
        cr.curve_to(10, 5.8, 10.6, 2.2, 12, 2.2)
        cr.curve_to(13.4, 2.2, 14, 5.8, 14.2, 9.6)
        for point in [
            (17.1, 11.4),
            (17.1, 7.9),
            (20, 7.9),
            (20.7, 16.9),
            (14, 15),
            (13.5, 18),
            (15.1, 20.9),
            (8.9, 20.9),
            (10.5, 18),
            (10, 15),
            (3.3, 16.9),
            (4, 7.9),
            (6.9, 7.9),
            (6.9, 11.4),
        ]:
            cr.line_to(*point)
        face()

    elif name == "Waypoint":
        cr.move_to(12, 22)
        cr.curve_to(10, 18.6, 4.5, 13.6, 4.5, 9)
        cr.curve_to(4.5, -0.4, 19.5, -0.4, 19.5, 9)
        cr.curve_to(19.5, 13.6, 14, 18.6, 12, 22)
        face()
        cr.arc(12, 9, 2.6, 0, math.tau)
        cr.fill()

    elif name == "Lamp":
        cr.move_to(9, 16.5)
        cr.curve_to(9, 14, 6.5, 13.2, 6.5, 9.8)
        cr.curve_to(6.5, 2.2, 17.5, 2.2, 17.5, 9.8)
        cr.curve_to(17.5, 13.2, 15, 14, 15, 16.5)
        face()
        cr.set_source_rgba(*fill)
        cr.set_line_width(1.8)
        for start, end in [
            ((9.5, 19.2), (14.5, 19.2)),
            ((11, 21.5), (13, 21.5)),
            ((12, 1), (12, 2.2)),
            ((3.1, 5), (4.6, 6)),
            ((19.4, 6), (20.9, 5)),
        ]:
            line([start, end])
        cr.stroke()
    cr.restore()
