using System;
using System.Diagnostics.CodeAnalysis;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace Encrypted_chat_gui
{
    internal static class DrawingHelpers
    {
        public static GraphicsPath CreateRoundedPath(RectangleF bounds, float radius)
        {
            GraphicsPath path = new GraphicsPath();
            float diameter = radius * 2.0f;

            if (diameter <= 0.0f)
            {
                path.AddRectangle(bounds);
                return path;
            }

            if (diameter > bounds.Width)
            {
                diameter = bounds.Width;
            }

            if (diameter > bounds.Height)
            {
                diameter = bounds.Height;
            }

            RectangleF arc = new RectangleF(bounds.Location, new SizeF(diameter, diameter));

            path.AddArc(arc, 180, 90);
            arc.X = bounds.Right - diameter;
            path.AddArc(arc, 270, 90);
            arc.Y = bounds.Bottom - diameter;
            path.AddArc(arc, 0, 90);
            arc.X = bounds.Left;
            path.AddArc(arc, 90, 90);
            path.CloseFigure();

            return path;
        }

        public static Color LerpColor(Color from, Color to, float t)
        {
            int r = (int)(from.R + (to.R - from.R) * t);
            int g = (int)(from.G + (to.G - from.G) * t);
            int b = (int)(from.B + (to.B - from.B) * t);
            return Color.FromArgb(
                Math.Clamp(r, 0, 255),
                Math.Clamp(g, 0, 255),
                Math.Clamp(b, 0, 255));
        }
    }

    internal class RoundedPanel : Panel
    {
        public int CornerRadius { get; set; } = 14;
        public PanelRole Role { get; set; } = PanelRole.Surface;
        public Color FillColor { get; set; } = ThemeManager.Current.BgSurface;
        public Color BorderColor { get; set; } = ThemeManager.Current.BorderSubtle;
        public float BorderThickness { get; set; } = 1.2f;

        public RoundedPanel()
        {
            SetStyle(
                ControlStyles.UserPaint |
                ControlStyles.AllPaintingInWmPaint |
                ControlStyles.OptimizedDoubleBuffer |
                ControlStyles.ResizeRedraw |
                ControlStyles.SupportsTransparentBackColor,
                true);

            BackColor = Color.Transparent;
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);

            e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            RectangleF rect = new RectangleF(1.0f, 1.0f, Width - 3.0f, Height - 3.0f);

            using (GraphicsPath path = DrawingHelpers.CreateRoundedPath(rect, CornerRadius))
            using (SolidBrush fill = new SolidBrush(FillColor))
            using (Pen border = new Pen(BorderColor, BorderThickness))
            {
                e.Graphics.FillPath(fill, path);
                if (BorderThickness > 0.0f)
                {
                    e.Graphics.DrawPath(border, path);
                }
            }
        }
    }

    internal class PopButton : Button
    {
        private const int PopMargin = 4;
        private const int AnimIntervalMs = 15;
        private const float AnimStep = 0.2f;

        private readonly System.Windows.Forms.Timer animTimer;
        private float hoverProgress = 0.0f;
        private bool isHovered = false;
        private bool isPressed = false;

        public int CornerRadius { get; set; } = 12;
        public ButtonRole Role { get; set; } = ButtonRole.Default;
        public bool IsSelected { get; set; } = false;
        public Color BaseColor { get; set; } = Color.Empty;
        public Color HoverColor { get; set; } = Color.Empty;
        public Color BorderColor { get; set; } = Color.Empty;
        public Color HoverBorderColor { get; set; } = Color.Empty;

        public PopButton()
        {
            SetStyle(
                ControlStyles.UserPaint |
                ControlStyles.AllPaintingInWmPaint |
                ControlStyles.OptimizedDoubleBuffer |
                ControlStyles.ResizeRedraw |
                ControlStyles.SupportsTransparentBackColor,
                true);

            FlatStyle = FlatStyle.Flat;
            FlatAppearance.BorderSize = 0;
            BackColor = Color.Transparent;
            ForeColor = ThemeManager.Current.TextPrimary;
            Font = new Font("Segoe UI", 10.0f, FontStyle.Bold);
            Cursor = Cursors.Hand;

            animTimer = new System.Windows.Forms.Timer();
            animTimer.Interval = AnimIntervalMs;
            animTimer.Tick += OnAnimTick;
        }

        private void OnAnimTick(object? sender, EventArgs e)
        {
            float target = isHovered ? 1.0f : 0.0f;

            if (Math.Abs(hoverProgress - target) <= AnimStep)
            {
                hoverProgress = target;
                animTimer.Stop();
            }
            else if (hoverProgress < target)
            {
                hoverProgress += AnimStep;
            }
            else
            {
                hoverProgress -= AnimStep;
            }

            Invalidate();
        }

        protected override void OnMouseEnter(EventArgs e)
        {
            base.OnMouseEnter(e);
            isHovered = true;
            animTimer.Start();
        }

        protected override void OnMouseLeave(EventArgs e)
        {
            base.OnMouseLeave(e);
            isHovered = false;
            isPressed = false;
            animTimer.Start();
        }

        protected override void OnMouseDown(MouseEventArgs mevent)
        {
            base.OnMouseDown(mevent);
            if (mevent.Button == MouseButtons.Left)
            {
                isPressed = true;
                Invalidate();
            }
        }

        protected override void OnMouseUp(MouseEventArgs mevent)
        {
            base.OnMouseUp(mevent);
            isPressed = false;
            Invalidate();
        }

        protected override void OnPaint(PaintEventArgs pevent)
        {
            ThemePalette p = ThemeManager.Current;
            pevent.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            pevent.Graphics.Clear(GetEffectiveParentColor(Parent, p));

            Color baseCol = p.BgElevated;
            Color hoverCol = p.BgElevatedHover;
            Color borderCol = p.BorderSubtle;
            Color hoverBorderCol = p.AccentBorderGlow;
            Color textCol = p.TextPrimary;

            if (Role == ButtonRole.Primary)
            {
                baseCol = p.AccentPrimary;
                hoverCol = p.AccentPrimaryHover;
                borderCol = p.AccentPrimaryHover;
                hoverBorderCol = p.AccentBorderGlow;
                textCol = Color.White;
            }
            else if (Role == ButtonRole.Danger)
            {
                hoverCol = p.AccentDanger;
                hoverBorderCol = p.AccentDangerHover;
                if (hoverProgress > 0.4f)
                {
                    textCol = Color.White;
                }
            }
            else if (Role == ButtonRole.Toggle && IsSelected)
            {
                baseCol = p.BgSelectedToggle;
                hoverCol = p.AccentPrimary;
                borderCol = p.AccentPrimaryHover;
                hoverBorderCol = p.AccentBorderGlow;
            }

            if (BaseColor != Color.Empty)
            {
                baseCol = BaseColor;
            }
            if (HoverColor != Color.Empty)
            {
                hoverCol = HoverColor;
            }
            if (BorderColor != Color.Empty)
            {
                borderCol = BorderColor;
            }
            if (HoverBorderColor != Color.Empty)
            {
                hoverBorderCol = HoverBorderColor;
            }

            float t = hoverProgress;
            float lift = isPressed ? 0.5f : (t * 2.5f);
            float expand = isPressed ? -0.5f : (t * 1.4f);

            RectangleF rect = new RectangleF(
                PopMargin - expand,
                PopMargin - lift,
                Math.Max(10.0f, Width - (PopMargin * 2) + (expand * 2.0f)),
                Math.Max(10.0f, Height - (PopMargin * 2) + (expand * 1.1f)));

            Color fill = Enabled ? DrawingHelpers.LerpColor(baseCol, hoverCol, t) : p.BgSurface;
            Color border = Enabled ? DrawingHelpers.LerpColor(borderCol, hoverBorderCol, t) : p.BorderSubtle;
            Color finalText = Enabled ? textCol : p.TextSecondary;

            if (Enabled && t > 0.05f && !isPressed)
            {
                RectangleF shadowRect = new RectangleF(rect.X, rect.Y + 3.0f, rect.Width, rect.Height);
                using (GraphicsPath shadowPath = DrawingHelpers.CreateRoundedPath(shadowRect, CornerRadius))
                using (SolidBrush shadowBrush = new SolidBrush(Color.FromArgb((int)(65 * t), 0, 0, 0)))
                {
                    pevent.Graphics.FillPath(shadowBrush, shadowPath);
                }
            }

            using (GraphicsPath path = DrawingHelpers.CreateRoundedPath(rect, CornerRadius))
            using (SolidBrush brush = new SolidBrush(fill))
            using (Pen pen = new Pen(border, (t > 0.1f || IsSelected) ? 1.6f : 1.1f))
            {
                pevent.Graphics.FillPath(brush, path);
                pevent.Graphics.DrawPath(pen, path);
            }

            TextRenderer.DrawText(
                pevent.Graphics,
                Text,
                Font,
                Rectangle.Round(rect),
                finalText,
                TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis);
        }

        private static Color GetEffectiveParentColor(Control? control, ThemePalette p)
        {
            Control? current = control;
            while (current != null)
            {
                if (current is RoundedPanel rp)
                {
                    return rp.FillColor;
                }

                if (current.BackColor != Color.Transparent && current.BackColor.A == 255)
                {
                    return current.BackColor;
                }

                current = current.Parent;
            }

            return p.BgPrimary;
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing)
            {
                animTimer.Stop();
                animTimer.Dispose();
            }

            base.Dispose(disposing);
        }
    }

    internal class RoundedTextBox : RoundedPanel
    {
        public TextBox InnerBox { get; }

        [AllowNull]
        public override string Text
        {
            get => InnerBox.Text;
            set => InnerBox.Text = value ?? "";
        }

        public RoundedTextBox()
        {
            Role = PanelRole.Input;
            CornerRadius = 10;
            FillColor = ThemeManager.Current.BgInput;
            BorderColor = ThemeManager.Current.BorderSubtle;
            Padding = new Padding(12, 8, 12, 8);

            InnerBox = new TextBox();
            InnerBox.BorderStyle = BorderStyle.None;
            InnerBox.BackColor = ThemeManager.Current.BgInput;
            InnerBox.ForeColor = ThemeManager.Current.TextPrimary;
            InnerBox.Font = new Font("Segoe UI", 10.5f);
            InnerBox.Dock = DockStyle.Fill;

            InnerBox.GotFocus += (sender, e) =>
            {
                BorderColor = ThemeManager.Current.AccentPrimaryHover;
                Invalidate();
            };

            InnerBox.LostFocus += (sender, e) =>
            {
                BorderColor = ThemeManager.Current.BorderSubtle;
                Invalidate();
            };

            Controls.Add(InnerBox);
            Click += (sender, e) => InnerBox.Focus();
        }
    }
}