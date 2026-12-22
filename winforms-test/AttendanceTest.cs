using System;
using System.Drawing;
using System.Windows.Forms;

namespace AttendanceTest
{
    public class TestForm : Form
    {
        private ComboBox cmb;
        private Label lblPick;

        public TestForm()
        {
            Text = "Attendance Test";
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            MinimizeBox = true;
            ClientSize = new Size(560, 300);
            BackColor = Color.White;
            Font = new Font("Tahoma", 10f);
            RightToLeft = RightToLeft.Yes;
            RightToLeftLayout = true;

            Label ok = new Label();
            ok.Text = "OK - .NET Framework 3.5 is working";
            ok.Font = new Font("Tahoma", 13f, FontStyle.Bold);
            ok.ForeColor = Color.FromArgb(22, 134, 109);
            ok.SetBounds(20, 18, 520, 28);
            ok.TextAlign = ContentAlignment.MiddleCenter;
            Controls.Add(ok);

            Label ar = new Label();
            ar.Text = "\u0627\u0644\u0646\u0633\u062E\u0629 \u062F\u064A \u0627\u0634\u062A\u063A\u0644\u062A: \u064A\u0639\u0646\u064A .NET 3.5 \u0645\u0648\u062C\u0648\u062F \u0648\u0634\u063A\u0627\u0644 \u0639\u0644\u0649 \u0627\u0644\u062C\u0647\u0627\u0632";
            ar.Font = new Font("Tahoma", 11f);
            ar.SetBounds(20, 52, 520, 26);
            ar.TextAlign = ContentAlignment.MiddleCenter;
            Controls.Add(ar);

            string arch = Environment.GetEnvironmentVariable("PROCESSOR_ARCHITEW6432");
            if (arch == null || arch.Length == 0) { arch = Environment.GetEnvironmentVariable("PROCESSOR_ARCHITECTURE"); }
            if (arch == null || arch.Length == 0) { arch = "unknown"; }

            Label info = new Label();
            info.Text = "CLR: " + Environment.Version.ToString() + "   |   Windows: " + Environment.OSVersion.Version.ToString()
                + "   |   CPU arch: " + arch;
            info.ForeColor = Color.DimGray;
            info.SetBounds(20, 82, 520, 22);
            info.TextAlign = ContentAlignment.MiddleCenter;
            Controls.Add(info);

            Label arHint = new Label();
            arHint.Text = "\u0627\u062E\u062A\u0631 \u0645\u0646 \u0627\u0644\u0642\u0627\u0626\u0645\u0629:";
            arHint.SetBounds(20, 122, 200, 24);
            Controls.Add(arHint);

            cmb = new ComboBox();
            cmb.DropDownStyle = ComboBoxStyle.DropDownList;
            cmb.Font = new Font("Tahoma", 11f);
            cmb.SetBounds(20, 148, 300, 26);
            cmb.Items.Add("\u062D\u0627\u0636\u0631");
            cmb.Items.Add("\u063A\u0627\u0626\u0628");
            cmb.Items.Add("\u0625\u062C\u0627\u0632\u0629");
            cmb.Items.Add("\u0645\u0623\u0645\u0648\u0631\u064A\u0629");
            cmb.SelectedIndexChanged += new EventHandler(OnPick);
            Controls.Add(cmb);

            lblPick = new Label();
            lblPick.Text = "\u0627\u0644\u0645\u062E\u062A\u0627\u0631: -";
            lblPick.Font = new Font("Tahoma", 11f, FontStyle.Bold);
            lblPick.ForeColor = Color.FromArgb(16, 36, 58);
            lblPick.SetBounds(20, 182, 520, 26);
            Controls.Add(lblPick);

            Label foot = new Label();
            foot.Text = "\u0644\u0648 \u0627\u0644\u0643\u0644\u0627\u0645 \u0627\u0644\u0639\u0631\u0628\u064A \u0641\u0648\u0642 \u0638\u0627\u0647\u0631 \u0635\u062D \u0648\u0645\u0638\u0628\u0648\u0637\u060C \u064A\u0628\u0642\u0649 \u0627\u0644\u0639\u0631\u0628\u064A \u0634\u063A\u0627\u0644.";
            foot.ForeColor = Color.DimGray;
            foot.SetBounds(20, 226, 520, 22);
            foot.TextAlign = ContentAlignment.MiddleCenter;
            Controls.Add(foot);

            Button close = new Button();
            close.Text = "\u0625\u063A\u0644\u0627\u0642";
            close.SetBounds(230, 256, 100, 30);
            close.Click += new EventHandler(OnClose);
            Controls.Add(close);
        }

        private void OnPick(object sender, EventArgs e)
        {
            lblPick.Text = "\u0627\u0644\u0645\u062E\u062A\u0627\u0631: " + cmb.SelectedItem.ToString();
        }

        private void OnClose(object sender, EventArgs e)
        {
            Close();
        }

        [STAThread]
        public static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new TestForm());
        }
    }
}
