using System;
using System.Diagnostics.CodeAnalysis;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace Encrypted_chat_gui
{
    internal static class ThemeColors
    {
        public static readonly Color BgPrimary = Color.FromArgb(14, 17, 23);
        public static readonly Color BgSidebar = Color.FromArgb(20, 24, 33);
        public static readonly Color BgSurface = Color.FromArgb(26, 32, 44);
        public static readonly Color BgElevated = Color.FromArgb(34, 42, 58);
        public static readonly Color BgElevatedHover = Color.FromArgb(46, 58, 80);
        public static readonly Color BgSelectedToggle = Color.FromArgb(30, 58, 95);
        public static readonly Color BgInput = Color.FromArgb(18, 22, 30);

        public static readonly Color BorderSubtle = Color.FromArgb(48, 58, 78);
        public static readonly Color AccentPrimary = Color.FromArgb(37, 99, 235);
        public static readonly Color AccentPrimaryHover = Color.FromArgb(59, 130, 246);
        public static readonly Color AccentBorderGlow = Color.FromArgb(96, 165, 250);
        public static readonly Color AccentSuccess = Color.FromArgb(16, 185, 129);
        public static readonly Color AccentWarning = Color.FromArgb(245, 158, 11);
        public static readonly Color AccentDanger = Color.FromArgb(185, 28, 28);
        public static readonly Color AccentDangerHover = Color.FromArgb(220, 38, 38);

        public static readonly Color TextPrimary = Color.FromArgb(241, 245, 249);
        public static readonly Color TextSecondary = Color.FromArgb(148, 163, 184);
        public static readonly Color TextSent = Color.FromArgb(96, 165, 250);
        public static readonly Color TextPeer = Color.FromArgb(52, 211, 153);
    }

    internal static class ModernTheme
    {
        private const int DwmUseImmersiveDarkMode = 20;

        [DllImport("dwmapi.dll")]
        private static extern int DwmSetWindowAttribute(
            IntPtr hwnd,
            int attr,
            ref int attrValue,
            int attrSize);

        public static void ApplyDarkTitleBar(Form form)
        {
            form.HandleCreated += (sender, e) =>
            {
                try
                {
                    int useDark = 1;
                    DwmSetWindowAttribute(
                        form.Handle,
                        DwmUseImmersiveDarkMode,
                        ref useDark,
                        sizeof(int));
                }
                catch
                {
                    // Ignore on older OS versions
                }
            };
        }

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
        public Color FillColor { get; set; } = ThemeColors.BgSurface;
        public Color BorderColor { get; set; } = ThemeColors.BorderSubtle;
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

            using (GraphicsPath path = ModernTheme.CreateRoundedPath(rect, CornerRadius))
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
        public Color BaseColor { get; set; } = ThemeColors.BgElevated;
        public Color HoverColor { get; set; } = ThemeColors.BgElevatedHover;
        public Color BorderColor { get; set; } = ThemeColors.BorderSubtle;
        public Color HoverBorderColor { get; set; } = ThemeColors.AccentBorderGlow;
        public bool IsSelected { get; set; } = false;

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
            ForeColor = ThemeColors.TextPrimary;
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
            pevent.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            pevent.Graphics.Clear(GetEffectiveParentColor(Parent));

            float t = hoverProgress;
            float lift = isPressed ? 0.5f : (t * 2.5f);
            float expand = isPressed ? -0.5f : (t * 1.4f);

            RectangleF rect = new RectangleF(
                PopMargin - expand,
                PopMargin - lift,
                Math.Max(10.0f, Width - (PopMargin * 2) + (expand * 2.0f)),
                Math.Max(10.0f, Height - (PopMargin * 2) + (expand * 1.1f)));

            Color effectiveBase = IsSelected ? ThemeColors.BgSelectedToggle : BaseColor;
            Color effectiveHover = IsSelected ? ThemeColors.AccentPrimary : HoverColor;
            Color effectiveBorder = IsSelected ? ThemeColors.AccentPrimaryHover : BorderColor;

            Color fill = Enabled
                ? ModernTheme.LerpColor(effectiveBase, effectiveHover, t)
                : ThemeColors.BgSurface;

            Color border = Enabled
                ? ModernTheme.LerpColor(effectiveBorder, HoverBorderColor, t)
                : ThemeColors.BorderSubtle;

            Color textCol = Enabled ? ForeColor : ThemeColors.TextSecondary;

            if (Enabled && t > 0.05f && !isPressed)
            {
                RectangleF shadowRect = new RectangleF(
                    rect.X,
                    rect.Y + 3.0f,
                    rect.Width,
                    rect.Height);

                using (GraphicsPath shadowPath = ModernTheme.CreateRoundedPath(shadowRect, CornerRadius))
                using (SolidBrush shadowBrush = new SolidBrush(Color.FromArgb((int)(70 * t), 0, 0, 0)))
                {
                    pevent.Graphics.FillPath(shadowBrush, shadowPath);
                }
            }

            using (GraphicsPath path = ModernTheme.CreateRoundedPath(rect, CornerRadius))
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
                textCol,
                TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis);
        }

        private static Color GetEffectiveParentColor(Control? control)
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

            return ThemeColors.BgPrimary;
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
            CornerRadius = 10;
            FillColor = ThemeColors.BgInput;
            BorderColor = ThemeColors.BorderSubtle;
            Padding = new Padding(12, 8, 12, 8);

            InnerBox = new TextBox();
            InnerBox.BorderStyle = BorderStyle.None;
            InnerBox.BackColor = ThemeColors.BgInput;
            InnerBox.ForeColor = ThemeColors.TextPrimary;
            InnerBox.Font = new Font("Segoe UI", 10.5f);
            InnerBox.Dock = DockStyle.Fill;

            InnerBox.GotFocus += (sender, e) =>
            {
                BorderColor = ThemeColors.AccentPrimaryHover;
                Invalidate();
            };

            InnerBox.LostFocus += (sender, e) =>
            {
                BorderColor = ThemeColors.BorderSubtle;
                Invalidate();
            };

            Controls.Add(InnerBox);
            Click += (sender, e) => InnerBox.Focus();
        }
    }
}