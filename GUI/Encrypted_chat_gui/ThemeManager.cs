using System;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace Encrypted_chat_gui
{
    internal enum ButtonRole
    {
        Default,
        Primary,
        Danger,
        Toggle
    }

    internal enum PanelRole
    {
        None,
        Primary,
        Sidebar,
        Surface,
        Input
    }

    internal class ThemePalette
    {
        public string Name { get; set; } = "Dark";
        public bool IsDarkTitleBar { get; set; } = true;
        public bool IsCustom { get; set; } = false;

        public Color BgPrimary { get; set; }
        public Color BgSidebar { get; set; }
        public Color BgSurface { get; set; }
        public Color BgElevated { get; set; }
        public Color BgElevatedHover { get; set; }
        public Color BgSelectedToggle { get; set; }
        public Color BgInput { get; set; }

        public Color BorderSubtle { get; set; }
        public Color AccentPrimary { get; set; }
        public Color AccentPrimaryHover { get; set; }
        public Color AccentBorderGlow { get; set; }
        public Color AccentSuccess { get; set; }
        public Color AccentWarning { get; set; }
        public Color AccentDanger { get; set; }
        public Color AccentDangerHover { get; set; }

        public Color TextPrimary { get; set; }
        public Color TextSecondary { get; set; }
        public Color TextSent { get; set; }
        public Color TextPeer { get; set; }
    }

    internal static class ThemeManager
    {
        private const int DwmUseImmersiveDarkMode = 20;

        [DllImport("dwmapi.dll")]
        private static extern int DwmSetWindowAttribute(
            IntPtr hwnd,
            int attr,
            ref int attrValue,
            int attrSize);

        public static ThemePalette Current { get; private set; } = CreateDark();

        // -- 4 Built-In Theme Presets -- //

        public static ThemePalette CreateDark()
        {
            return new ThemePalette
            {
                Name = "Dark",
                IsDarkTitleBar = true,
                BgPrimary = Color.FromArgb(14, 17, 23),
                BgSidebar = Color.FromArgb(20, 24, 33),
                BgSurface = Color.FromArgb(26, 32, 44),
                BgElevated = Color.FromArgb(34, 42, 58),
                BgElevatedHover = Color.FromArgb(46, 58, 80),
                BgSelectedToggle = Color.FromArgb(30, 58, 95),
                BgInput = Color.FromArgb(18, 22, 30),
                BorderSubtle = Color.FromArgb(48, 58, 78),
                AccentPrimary = Color.FromArgb(37, 99, 235),
                AccentPrimaryHover = Color.FromArgb(59, 130, 246),
                AccentBorderGlow = Color.FromArgb(96, 165, 250),
                AccentSuccess = Color.FromArgb(16, 185, 129),
                AccentWarning = Color.FromArgb(245, 158, 11),
                AccentDanger = Color.FromArgb(185, 28, 28),
                AccentDangerHover = Color.FromArgb(220, 38, 38),
                TextPrimary = Color.FromArgb(241, 245, 249),
                TextSecondary = Color.FromArgb(148, 163, 184),
                TextSent = Color.FromArgb(96, 165, 250),
                TextPeer = Color.FromArgb(52, 211, 153)
            };
        }

        public static ThemePalette CreateLight()
        {
            return new ThemePalette
            {
                Name = "Light",
                IsDarkTitleBar = false,
                BgPrimary = Color.FromArgb(241, 245, 249),
                BgSidebar = Color.FromArgb(226, 232, 240),
                BgSurface = Color.FromArgb(255, 255, 255),
                BgElevated = Color.FromArgb(236, 241, 247),
                BgElevatedHover = Color.FromArgb(219, 230, 245),
                BgSelectedToggle = Color.FromArgb(219, 234, 254),
                BgInput = Color.FromArgb(248, 250, 252),
                BorderSubtle = Color.FromArgb(203, 213, 225),
                AccentPrimary = Color.FromArgb(37, 99, 235),
                AccentPrimaryHover = Color.FromArgb(29, 78, 216),
                AccentBorderGlow = Color.FromArgb(59, 130, 246),
                AccentSuccess = Color.FromArgb(5, 150, 105),
                AccentWarning = Color.FromArgb(217, 119, 6),
                AccentDanger = Color.FromArgb(220, 38, 38),
                AccentDangerHover = Color.FromArgb(185, 28, 28),
                TextPrimary = Color.FromArgb(15, 23, 42),
                TextSecondary = Color.FromArgb(71, 85, 105),
                TextSent = Color.FromArgb(29, 78, 216),
                TextPeer = Color.FromArgb(4, 120, 87)
            };
        }

        public static ThemePalette CreateContrast()
        {
            return new ThemePalette
            {
                Name = "Contrast",
                IsDarkTitleBar = true,
                BgPrimary = Color.FromArgb(0, 0, 0),
                BgSidebar = Color.FromArgb(6, 6, 6),
                BgSurface = Color.FromArgb(10, 10, 12),
                BgElevated = Color.FromArgb(18, 18, 22),
                BgElevatedHover = Color.FromArgb(0, 56, 70),
                BgSelectedToggle = Color.FromArgb(0, 72, 90),
                BgInput = Color.FromArgb(0, 0, 0),
                BorderSubtle = Color.FromArgb(0, 229, 255),
                AccentPrimary = Color.FromArgb(0, 184, 212),
                AccentPrimaryHover = Color.FromArgb(0, 229, 255),
                AccentBorderGlow = Color.FromArgb(57, 255, 20),
                AccentSuccess = Color.FromArgb(57, 255, 20),
                AccentWarning = Color.FromArgb(255, 234, 0),
                AccentDanger = Color.FromArgb(213, 0, 109),
                AccentDangerHover = Color.FromArgb(255, 42, 109),
                TextPrimary = Color.FromArgb(255, 255, 255),
                TextSecondary = Color.FromArgb(0, 229, 255),
                TextSent = Color.FromArgb(0, 229, 255),
                TextPeer = Color.FromArgb(57, 255, 20)
            };
        }

        public static ThemePalette CreateCoffee()
        {
            return new ThemePalette
            {
                Name = "Coffee",
                IsDarkTitleBar = true,
                BgPrimary = Color.FromArgb(28, 21, 17),
                BgSidebar = Color.FromArgb(38, 28, 22),
                BgSurface = Color.FromArgb(48, 36, 28),
                BgElevated = Color.FromArgb(64, 48, 38),
                BgElevatedHover = Color.FromArgb(84, 63, 49),
                BgSelectedToggle = Color.FromArgb(105, 72, 46),
                BgInput = Color.FromArgb(24, 18, 14),
                BorderSubtle = Color.FromArgb(104, 79, 60),
                AccentPrimary = Color.FromArgb(166, 113, 68),
                AccentPrimaryHover = Color.FromArgb(198, 140, 88),
                AccentBorderGlow = Color.FromArgb(230, 194, 158),
                AccentSuccess = Color.FromArgb(143, 188, 130),
                AccentWarning = Color.FromArgb(230, 178, 92),
                AccentDanger = Color.FromArgb(168, 50, 45),
                AccentDangerHover = Color.FromArgb(204, 68, 60),
                TextPrimary = Color.FromArgb(250, 240, 230),
                TextSecondary = Color.FromArgb(200, 176, 154),
                TextSent = Color.FromArgb(230, 184, 138),
                TextPeer = Color.FromArgb(168, 198, 159)
            };
        }

        // Derives a cohesive full palette from 4 user-chosen colors
        public static ThemePalette CreateCustom(Color bg, Color surface, Color accent, Color text)
        {
            bool isDark = IsColorDark(bg);
            Color shiftBase = isDark ? Color.White : Color.Black;

            return new ThemePalette
            {
                Name = "Custom",
                IsDarkTitleBar = isDark,
                IsCustom = true,
                BgPrimary = bg,
                BgSidebar = Blend(bg, surface, 0.45f),
                BgSurface = surface,
                BgElevated = Blend(surface, shiftBase, isDark ? 0.08f : 0.06f),
                BgElevatedHover = Blend(surface, accent, 0.25f),
                BgSelectedToggle = Blend(surface, accent, 0.35f),
                BgInput = Blend(bg, Color.Black, isDark ? 0.2f : -0.05f),
                BorderSubtle = Blend(surface, shiftBase, isDark ? 0.18f : 0.2f),
                AccentPrimary = accent,
                AccentPrimaryHover = Blend(accent, shiftBase, 0.18f),
                AccentBorderGlow = Blend(accent, Color.White, 0.35f),
                AccentSuccess = isDark ? Color.FromArgb(52, 211, 153) : Color.FromArgb(5, 150, 105),
                AccentWarning = isDark ? Color.FromArgb(245, 158, 11) : Color.FromArgb(217, 119, 6),
                AccentDanger = Color.FromArgb(185, 28, 28),
                AccentDangerHover = Color.FromArgb(220, 38, 38),
                TextPrimary = text,
                TextSecondary = Blend(text, surface, 0.38f),
                TextSent = Blend(accent, shiftBase, isDark ? 0.25f : -0.15f),
                TextPeer = isDark ? Color.FromArgb(52, 211, 153) : Color.FromArgb(4, 120, 87)
            };
        }

        // -- Serialization for SQLite user_settings -- //

        public static string Serialize(ThemePalette p)
        {
            if (!p.IsCustom)
            {
                return "preset:" + p.Name;
            }

            return "custom:" +
                   ColorToHex(p.BgPrimary) + ";" +
                   ColorToHex(p.BgSurface) + ";" +
                   ColorToHex(p.AccentPrimary) + ";" +
                   ColorToHex(p.TextPrimary);
        }

        public static ThemePalette Deserialize(string? raw)
        {
            if (string.IsNullOrWhiteSpace(raw))
            {
                return CreateDark();
            }

            if (raw.StartsWith("preset:", StringComparison.OrdinalIgnoreCase))
            {
                string presetName = raw.Substring("preset:".Length).Trim();
                if (presetName.Equals("Light", StringComparison.OrdinalIgnoreCase))
                {
                    return CreateLight();
                }

                if (presetName.Equals("Contrast", StringComparison.OrdinalIgnoreCase))
                {
                    return CreateContrast();
                }

                if (presetName.Equals("Coffee", StringComparison.OrdinalIgnoreCase))
                {
                    return CreateCoffee();
                }

                return CreateDark();
            }

            if (raw.StartsWith("custom:", StringComparison.OrdinalIgnoreCase))
            {
                string[] parts = raw.Substring("custom:".Length).Split(';');
                if (parts.Length == 4)
                {
                    try
                    {
                        Color bg = ColorTranslator.FromHtml(parts[0]);
                        Color surface = ColorTranslator.FromHtml(parts[1]);
                        Color accent = ColorTranslator.FromHtml(parts[2]);
                        Color text = ColorTranslator.FromHtml(parts[3]);
                        return CreateCustom(bg, surface, accent, text);
                    }
                    catch
                    {
                        return CreateDark();
                    }
                }
            }

            return CreateDark();
        }

        // -- Live Theme Application Across Form -- //

        public static void SetTheme(ThemePalette palette, Form targetForm)
        {
            Current = palette;
            ApplyToForm(targetForm);
        }

        public static void ApplyTitleBar(Form form, bool isDark)
        {
            if (!form.IsHandleCreated)
            {
                form.HandleCreated += (sender, e) => ApplyTitleBar(form, Current.IsDarkTitleBar);
                return;
            }

            try
            {
                int flag = isDark ? 1 : 0;
                DwmSetWindowAttribute(form.Handle, DwmUseImmersiveDarkMode, ref flag, sizeof(int));
            }
            catch
            {
                // Ignore on older OS versions
            }
        }

        public static void ApplyToForm(Form form)
        {
            ThemePalette p = Current;
            form.BackColor = p.BgPrimary;
            form.ForeColor = p.TextPrimary;
            ApplyTitleBar(form, p.IsDarkTitleBar);
            ApplyRecursive(form, p);
            form.Invalidate(true);
        }

        private static void ApplyRecursive(Control parent, ThemePalette p)
        {
            for (int i = 0; i < parent.Controls.Count; i++)
            {
                Control c = parent.Controls[i];
                string tag = (c.Tag as string) ?? "";

                if (c is RoundedTextBox rtb)
                {
                    rtb.FillColor = p.BgInput;
                    rtb.BorderColor = rtb.InnerBox.Focused ? p.AccentPrimaryHover : p.BorderSubtle;
                    rtb.InnerBox.BackColor = p.BgInput;
                    rtb.InnerBox.ForeColor = p.TextPrimary;
                    rtb.Invalidate();
                    continue;
                }
                else if (c is RoundedPanel rp)
                {
                    if (rp.Role == PanelRole.Sidebar)
                    {
                        rp.FillColor = p.BgSidebar;
                    }
                    else if (rp.Role == PanelRole.Input)
                    {
                        rp.FillColor = p.BgInput;
                    }
                    else if (rp.Role == PanelRole.Primary)
                    {
                        rp.FillColor = p.BgPrimary;
                    }
                    else
                    {
                        rp.FillColor = p.BgSurface;
                    }

                    rp.BorderColor = p.BorderSubtle;
                    rp.Invalidate();
                }
                else if (c is PopButton btn)
                {
                    btn.ForeColor = (btn.Role == ButtonRole.Primary) ? Color.White : p.TextPrimary;
                    btn.Invalidate();
                }
                else if (c is Label lbl)
                {
                    if (tag == "secondary")
                    {
                        lbl.ForeColor = p.TextSecondary;
                    }
                    else if (tag == "success")
                    {
                        lbl.ForeColor = p.AccentSuccess;
                    }
                    else if (tag == "warning")
                    {
                        lbl.ForeColor = p.AccentWarning;
                    }
                    else if (tag == "danger")
                    {
                        lbl.ForeColor = p.AccentDangerHover;
                    }
                    else
                    {
                        lbl.ForeColor = p.TextPrimary;
                    }
                }
                else if (c is ListBox lb)
                {
                    lb.BackColor = p.BgInput;
                    lb.ForeColor = p.TextPrimary;
                }
                else if (c is RichTextBox rtbLog)
                {
                    rtbLog.BackColor = p.BgSurface;
                    rtbLog.ForeColor = p.TextPrimary;
                }
                else if (c is Panel || c is FlowLayoutPanel)
                {
                    if (tag == "sidebar")
                    {
                        c.BackColor = p.BgSidebar;
                    }
                    else if (tag == "surface")
                    {
                        c.BackColor = p.BgSurface;
                    }
                    else if (tag == "primary")
                    {
                        c.BackColor = p.BgPrimary;
                    }
                }

                ApplyRecursive(c, p);
            }
        }

        // Builds the corner dropdown menu with 4 presets + custom color-map pickers
        public static ContextMenuStrip BuildThemeMenu(Form owner, Action<ThemePalette> onSelectTheme)
        {
            ContextMenuStrip menu = new ContextMenuStrip();
            menu.ShowImageMargin = false;
            menu.Font = new Font("Segoe UI", 9.5f);

            menu.Opening += (sender, e) =>
            {
                menu.BackColor = Current.BgSurface;
                menu.ForeColor = Current.TextPrimary;
                for (int i = 0; i < menu.Items.Count; i++)
                {
                    menu.Items[i].BackColor = Current.BgSurface;
                    menu.Items[i].ForeColor = Current.TextPrimary;
                }
            };

            menu.Items.Add("Dark (Default)", null, (s, e) => onSelectTheme(CreateDark()));
            menu.Items.Add("Light (White Mode)", null, (s, e) => onSelectTheme(CreateLight()));
            menu.Items.Add("Contrast (Black & Neon)", null, (s, e) => onSelectTheme(CreateContrast()));
            menu.Items.Add("Coffee (Espresso)", null, (s, e) => onSelectTheme(CreateCoffee()));
            menu.Items.Add(new ToolStripSeparator());

            menu.Items.Add("Custom Background...", null, (s, e) =>
            {
                Color? picked = PickColor(owner, Current.BgPrimary);
                if (picked.HasValue)
                {
                    onSelectTheme(CreateCustom(picked.Value, Current.BgSurface, Current.AccentPrimary, Current.TextPrimary));
                }
            });

            menu.Items.Add("Custom Card Color...", null, (s, e) =>
            {
                Color? picked = PickColor(owner, Current.BgSurface);
                if (picked.HasValue)
                {
                    onSelectTheme(CreateCustom(Current.BgPrimary, picked.Value, Current.AccentPrimary, Current.TextPrimary));
                }
            });

            menu.Items.Add("Custom Accent Color...", null, (s, e) =>
            {
                Color? picked = PickColor(owner, Current.AccentPrimary);
                if (picked.HasValue)
                {
                    onSelectTheme(CreateCustom(Current.BgPrimary, Current.BgSurface, picked.Value, Current.TextPrimary));
                }
            });

            menu.Items.Add("Custom Text Color...", null, (s, e) =>
            {
                Color? picked = PickColor(owner, Current.TextPrimary);
                if (picked.HasValue)
                {
                    onSelectTheme(CreateCustom(Current.BgPrimary, Current.BgSurface, Current.AccentPrimary, picked.Value));
                }
            });

            return menu;
        }

        private static Color? PickColor(Form owner, Color initial)
        {
            using (ColorDialog dlg = new ColorDialog())
            {
                dlg.FullOpen = true;
                dlg.Color = initial;
                if (dlg.ShowDialog(owner) == DialogResult.OK)
                {
                    return dlg.Color;
                }
            }

            return null;
        }

        private static bool IsColorDark(Color c)
        {
            double lum = (0.299 * c.R) + (0.587 * c.G) + (0.114 * c.B);
            return lum < 128.0;
        }

        private static Color Blend(Color a, Color b, float amount)
        {
            float t = Math.Clamp(amount, 0.0f, 1.0f);
            int r = (int)(a.R + (b.R - a.R) * t);
            int g = (int)(a.G + (b.G - a.G) * t);
            int bl = (int)(a.B + (b.B - a.B) * t);
            return Color.FromArgb(
                Math.Clamp(r, 0, 255),
                Math.Clamp(g, 0, 255),
                Math.Clamp(bl, 0, 255));
        }

        private static string ColorToHex(Color c)
        {
            return "#" + c.R.ToString("X2") + c.G.ToString("X2") + c.B.ToString("X2");
        }
    }
}