using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace OrcaPlus
{
    internal sealed class UpdateDialog : Form
    {
        static readonly Color Orange = Color.FromArgb(255, 174, 126);
        static readonly Color Pink = Color.FromArgb(247, 126, 158);
        readonly float scale;
        readonly bool progress;
        string status = "Updating Orca PLUS...";
        int percent;

        public static bool Ask(string version)
        {
            using (var dialog = new UpdateDialog("Orca PLUS " + version +
                " is available.\r\nInstall the update and restart Orca PLUS now?", true, false))
                return dialog.ShowDialog() == DialogResult.Yes;
        }

        public static void Notice(string message, bool error)
        {
            using (var dialog = new UpdateDialog(message, false, error))
                dialog.ShowDialog();
        }

        public UpdateDialog() : this(null, false, false) { }

        UpdateDialog(string message, bool ask, bool error)
        {
            progress = message == null;
            Text = error ? "Orca PLUS update failed" : "Orca PLUS Update";
            FormBorderStyle = FormBorderStyle.None;
            ControlBox = false;
            ShowInTaskbar = false;
            StartPosition = FormStartPosition.CenterScreen;
            DoubleBuffered = true;
            AutoScaleMode = AutoScaleMode.None;
            using (var screen = Graphics.FromHwnd(IntPtr.Zero))
                scale = screen.DpiX / 96f;
            BackColor = Color.FromArgb(44, 44, 49);
            ForeColor = Color.FromArgb(244, 244, 245);
            Font = new Font("Segoe UI", 9.5f);
            ClientSize = new Size(Dip(380), Dip(108));

            if (!progress)
            {
                var body = new Label {
                    AutoSize = true, UseMnemonic = false, Text = message,
                    Location = new Point(Dip(22), Dip(46)),
                    MaximumSize = new Size(ClientSize.Width - Dip(44), 0)
                };
                Controls.Add(body);
                ClientSize = new Size(ClientSize.Width, body.Bottom + Dip(66));
                if (ask)
                {
                    AcceptButton = AddButton("Yes", DialogResult.Yes, 1);
                    CancelButton = AddButton("No", DialogResult.No, 0);
                    ActiveControl = (Button)CancelButton;
                }
                else
                    AcceptButton = CancelButton = AddButton("OK", DialogResult.OK, 0);
            }
            using (var outline = Round(ClientRectangle, Dip(9)))
                Region = new Region(outline);
        }

        int Dip(int value) { return (int)Math.Round(value * scale); }

        Button AddButton(string caption, DialogResult result, int offset)
        {
            bool primary = result != DialogResult.No;
            var button = new Button {
                Text = caption, DialogResult = result, FlatStyle = FlatStyle.Flat,
                Bounds = new Rectangle(ClientSize.Width - Dip(100 + offset * 86),
                    ClientSize.Height - Dip(48), Dip(78), Dip(28)),
                BackColor = primary ? Orange : Color.FromArgb(70, 70, 75),
                ForeColor = primary ? Color.FromArgb(34, 34, 40) : ForeColor
            };
            button.FlatAppearance.BorderSize = 0;
            button.FlatAppearance.MouseOverBackColor = primary ? Pink : Color.FromArgb(90, 90, 96);
            using (var outline = Round(button.ClientRectangle, Dip(6)))
                button.Region = new Region(outline);
            Controls.Add(button);
            return button;
        }

        public void SetProgress(string status, int percent)
        {
            percent = Math.Max(0, Math.Min(100, percent));
            if (this.status == status && this.percent == percent) return;
            this.status = status;
            this.percent = percent;
            AccessibleDescription = status + " " + percent + "%";
            Invalidate();
        }

        // Keep Alt+F4 from interrupting replacement. The installer closes us itself.
        protected override bool ProcessCmdKey(ref Message msg, Keys keyData)
        {
            if (progress && keyData == (Keys.Alt | Keys.F4)) return true;
            return base.ProcessCmdKey(ref msg, keyData);
        }

        static GraphicsPath Round(Rectangle r, int radius)
        {
            int d = Math.Min(2 * radius, Math.Min(r.Width, r.Height));
            var path = new GraphicsPath();
            path.AddArc(r.Left, r.Top, d, d, 180, 90);
            path.AddArc(r.Right - d, r.Top, d, d, 270, 90);
            path.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
            path.AddArc(r.Left, r.Bottom - d, d, d, 90, 90);
            path.CloseFigure();
            return path;
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            int width = ClientSize.Width - Dip(44);
            var border = new Rectangle(1, 1, ClientSize.Width - 2, ClientSize.Height - 2);
            using (var outline = Round(border, Dip(9)))
            {
                for (int i = 6; i > 0; --i)
                    using (var glow = new Pen(Color.FromArgb(4 * (7 - i), Orange), Dip(i * 3)))
                        g.DrawPath(glow, outline);
                using (var edge = new Pen(Orange, scale))
                    g.DrawPath(edge, outline);
            }
            const TextFormatFlags flags = TextFormatFlags.SingleLine | TextFormatFlags.NoPrefix |
                TextFormatFlags.NoPadding | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis;
            TextRenderer.DrawText(g, Text, Font, new Rectangle(Dip(22), Dip(14), width, Dip(22)), Orange, flags);
            if (!progress) return;

            var line = new Rectangle(Dip(22), Dip(40), width, Dip(22));
            TextRenderer.DrawText(g, percent + "%", Font, line, Pink, flags | TextFormatFlags.Right);
            line.Width -= Dip(52);
            TextRenderer.DrawText(g, status, Font, line, ForeColor, flags);

            var bar = new Rectangle(Dip(22), Dip(73), width, Dip(10));
            using (var track = Round(bar, bar.Height))
            using (var background = new SolidBrush(Color.FromArgb(70, 70, 75)))
                g.FillPath(background, track);
            if (percent == 0) return;
            bar.Width = Math.Max(1, width * percent / 100);
            using (var fill = Round(bar, bar.Height))
            using (var gradient = new LinearGradientBrush(bar, Orange, Pink, LinearGradientMode.Horizontal))
            {
                using (var halo = new Pen(Color.FromArgb(30, Orange), Dip(5)))
                    g.DrawPath(halo, fill);
                g.FillPath(gradient, fill);
            }
        }
    }
}
