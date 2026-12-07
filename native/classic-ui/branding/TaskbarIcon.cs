using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;

// Pixel-sized version of the RCL crest. Coordinates are in a 128 unit grid.
// The opening pose, maze turn order and transition times follow icon.gif.
public static class TaskbarIcon
{
    static readonly Color Lime = Color.FromArgb(238, 250, 91);
    static readonly Color Edge = Color.FromArgb(217, 227, 139);

    // Use the GIF's entrance and exit beats. Omit the tightest switchbacks
    // so adjacent lanes don't turn into a solid block at 16 and 24 px.
    static readonly PointF[] Trail = {
        new PointF(0, 57), new PointF(109, 57), new PointF(109, 14),
        new PointF(54, 14), new PointF(54, 29), new PointF(91, 29),
        new PointF(91, 43), new PointF(18, 43), new PointF(18, 22),
        new PointF(35, 22), new PointF(35, 4)
    };
    static readonly int[] Arrival = {328, 357, 370, 385, 393, 405, 413, 433, 445, 463, 490};
    static readonly int[] Departure = {445, 475, 488, 503, 511, 523, 531, 551, 563, 587, 622};

    static float Progress(int t, int a, int b)
    {
        return Math.Max(0f, Math.Min(1f, (t-a)/(float)(b-a)));
    }

    static void DrawTrail(Graphics g, int t)
    {
        using (var pen = new Pen(Edge, 6.5f)) {
            pen.StartCap = pen.EndCap = LineCap.Square;
            for (int i=1; i<Trail.Length; ++i) {
                float start = Progress(t, Departure[i-1], Departure[i]);
                float end = Progress(t, Arrival[i-1], Arrival[i]);
                if (start >= end) continue;
                PointF a=Trail[i-1], b=Trail[i];
                float dx=b.X-a.X, dy=b.Y-a.Y;
                g.DrawLine(pen, a.X+start*dx, a.Y+start*dy, a.X+end*dx, a.Y+end*dy);
            }
        }
    }

    // A custom small-size cut of the slanted letters with open counters.
    static void Mark(Graphics g, float move)
    {
        float width = 1f - .17f*move, height = 60 - 21*move;
        float y = 34 + 34*move;
        using (var path = new GraphicsPath())
        using (var brush = new SolidBrush(Lime))
        using (var border = new Pen(Color.Black, 7f)) {
            border.LineJoin = LineJoin.Round;
            Action<float[]> contour = xy => {
                var p = new PointF[xy.Length/2];
                for (int i=0; i<p.Length; i++) {
                    float v=xy[2*i+1]/60f;
                    p[i]=new PointF(64+(xy[2*i]+16*(1-v)-64)*width, y+height*v);
                }
                path.AddPolygon(p);
            };
            contour(new float[]{1,0, 32,0, 38,6, 38,29, 29,36, 39,60, 25,60, 16,37, 13,37, 13,60, 1,60});
            contour(new float[]{13,12, 26,12, 26,25, 13,25});
            contour(new float[]{51,0, 81,0, 81,22, 69,22, 69,13, 56,13, 56,47, 69,47, 69,38, 81,38, 81,60, 50,60, 44,54, 44,7});
            contour(new float[]{88,0, 101,0, 101,47, 124,47, 124,60, 88,60});
            g.DrawPath(border, path);
            g.FillPath(brush, path);
        }
    }

    public static Bitmap Render(int t)
    {
        var b = new Bitmap(512,512,PixelFormat.Format32bppArgb);
        using (Graphics g = Graphics.FromImage(b))
        using (var ring = new Pen(Edge, 7f))
        using (var bars = new Pen(Lime, 7f))
        using (var triangle = new SolidBrush(Edge)) {
            g.ScaleTransform(4,4);
            g.SmoothingMode=SmoothingMode.AntiAlias;
            g.FillEllipse(Brushes.Black,0,0,128,128);
            float move=Progress(t,328,375)-Progress(t,554,612);
            float top=1-Progress(t,350,370)+Progress(t,598,621);
            if (top>0) {
                ring.Color = Color.FromArgb((int)(255*top),Edge);
                triangle.Color = ring.Color;
                g.DrawArc(ring,5,5,118,118,216,33);
                g.DrawArc(ring,5,5,118,118,291,33);
                g.FillPolygon(triangle,new PointF[]{new PointF(46,4),new PointF(82,4),new PointF(64,25)});
                g.FillPolygon(Brushes.Black,new PointF[]{new PointF(58,9),new PointF(70,9),new PointF(64,16)});
            }
            ring.Color=Edge;
            g.DrawArc(ring,5,5,118,118,37,24+30*move);
            g.DrawArc(ring,5,5,118,118,119-30*move,24+30*move);
            bars.Color=Color.FromArgb((int)(255*(1-move)),Lime);
            for (int i=-2;i<=2;i++) {
                float x=64+i*11, y=125-2*i*i;
                g.DrawLine(bars,x,y,x,y-(23-6*Math.Abs(i))*(1-.4f*move));
            }
            DrawTrail(g,t);
            Mark(g,move);
        }
        return b;
    }
}
