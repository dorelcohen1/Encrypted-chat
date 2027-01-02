using System;
using System.Collections.Generic;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace Encrypted_chat_gui
{
    public partial class Form1 : Form
    {
        // -- Bridge & UI Constants -- //

        private const int BridgeFail = 0;
        private const int BridgeOk = 1;
        private const int BridgeNoNewMsg = 2;

        private const int MsgDirectionSent = 0;
        private const int DefaultPort = 8080;
        private const int MinPort = 1;
        private const int MaxPort = 65535;
        private const int MinUsernameLen = 1;
        private const int MaxUsernameLen = 32;

        private const int TextBufferSize = 4096;
        private const int TimestampBufferSize = 64;
        private const int NameBufferSize = 256;

        private const char CommandPrefix = '/';
        private const string CmdMenu = "/menu";
        private const string CmdExit = "/exit";
        private const string CmdHelp = "/help";
        private const string CmdNamePrefix = "/name ";
        private const string ThemeSettingKey = "theme";

        // -- P/Invoke Bridge Declarations -- //

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_RunSelfTests", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        private static extern int Chat_RunSelfTests();

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_GetUsers", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_GetUsers(StringBuilder output, int outputSize);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_UserExists", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_UserExists(string username);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_OpenUserProfile", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_OpenUserProfile(string username, int isNewUser);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_CloseDatabase", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        private static extern void Chat_CloseDatabase();

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_GetMyDisplayName", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_GetMyDisplayName(StringBuilder output, int outputSize);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_Host", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        private static extern int Chat_Host(int port);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_Connect", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_Connect(string ip, int port);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_GetPeerDisplayName", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_GetPeerDisplayName(StringBuilder output, int outputSize);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_SetPeerName", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_SetPeerName(string nickname);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_LoadRecentHistoryCount", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        private static extern int Chat_LoadRecentHistoryCount();

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_GetHistoryItem", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_GetHistoryItem(
            int index,
            out int outDirection,
            StringBuilder outTimestamp,
            int tsSize,
            StringBuilder outContent,
            int contentSize);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_SendMessage", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_SendMessage(
            string message,
            StringBuilder outTimestamp,
            int tsSize);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_ReceiveMessage", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_ReceiveMessage(
            StringBuilder outTimestamp,
            int tsSize,
            StringBuilder outMessage,
            int msgSize);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_IsConnected", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        private static extern int Chat_IsConnected();

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_Disconnect", CallingConvention = CallingConvention.Cdecl, ExactSpelling = true)]
        private static extern void Chat_Disconnect();

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_SetSetting", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_SetSetting(string key, string value);

        [DllImport("EncryptedChatBridge.dll", EntryPoint = "Chat_GetSetting", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode, ExactSpelling = true)]
        private static extern int Chat_GetSetting(string key, StringBuilder outValue, int outSize);

        // -- Chat Display Record (Used to Re-Color Messages on Theme Switch) -- //

        private sealed class ChatDisplayEntry
        {
            public bool IsRawHeading { get; set; }
            public bool IsSystem { get; set; }
            public string Timestamp { get; set; } = "";
            public string Sender { get; set; } = "";
            public string Message { get; set; } = "";
            public string ColorKind { get; set; } = "text";
        }

        // -- Single-Window Page Panels -- //

        private readonly Panel topThemeBar = new Panel();
        private readonly PopButton themeButton = new PopButton();
        private readonly Panel authViewPanel = new Panel();
        private readonly Panel mainMenuPanel = new Panel();
        private readonly Panel hostViewPanel = new Panel();
        private readonly Panel connectViewPanel = new Panel();
        private readonly Panel chatViewPanel = new Panel();

        // -- Auth View Controls -- //

        private readonly ListBox userListBox = new ListBox();
        private readonly Label securityBadge = new Label();
        private readonly Label authStatusLabel = new Label();
        private readonly RoundedPanel newUserInlinePanel = new RoundedPanel();
        private readonly RoundedTextBox newUsernameBox = new RoundedTextBox();

        // -- Main Menu Controls -- //

        private readonly Label identityLabel = new Label();

        // -- Host View Controls -- //

        private readonly RoundedTextBox hostPortBox = new RoundedTextBox();
        private readonly Label hostStatusLabel = new Label();
        private readonly PopButton hostStartBtn = new PopButton();
        private bool hostCallRunning = false;

        // -- Connect View Controls -- //

        private readonly PopButton loopbackToggleBtn = new PopButton();
        private readonly PopButton manualToggleBtn = new PopButton();
        private readonly Panel peerIpRowPanel = new Panel();
        private readonly RoundedTextBox connectIpBox = new RoundedTextBox();
        private readonly RoundedTextBox connectPortBox = new RoundedTextBox();
        private readonly Label connectStatusLabel = new Label();
        private readonly PopButton connectStartBtn = new PopButton();
        private bool useLoopbackMode = true;
        private bool connectCallRunning = false;

        // -- Chat View Controls -- //

        private readonly Label chatMyBadge = new Label();
        private readonly Label chatStatusLabel = new Label();
        private readonly Label chatPeerTitle = new Label();
        private readonly RichTextBox chatMessagesBox = new RichTextBox();
        private readonly RoundedTextBox chatInputBox = new RoundedTextBox();
        private readonly PopButton chatSendBtn = new PopButton();
        private readonly RoundedPanel renameInlineBar = new RoundedPanel();
        private readonly RoundedTextBox renameInputBox = new RoundedTextBox();

        private readonly List<ChatDisplayEntry> displayedEntries = new List<ChatDisplayEntry>();
        private bool bridgeLoaded = false;
        private bool userSignedIn = false;
        private CancellationTokenSource? receiveCancellation = null;

        public Form1()
        {
            InitializeComponent();
            ThemeManager.ApplyTitleBar(this, ThemeManager.Current.IsDarkTitleBar);

            Text = "Encrypted P2P Chat";
            AutoScaleMode = AutoScaleMode.None;
            Font = new Font("Segoe UI", 10.0f);
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new Size(960, 680);
            MinimumSize = new Size(760, 580);
            BackColor = ThemeManager.Current.BgPrimary;
            ForeColor = ThemeManager.Current.TextPrimary;

            BuildTopThemeBar();
            BuildAuthView();
            BuildMainMenuView();
            BuildHostView();
            BuildConnectView();
            BuildChatView();

            // Add Fill view panels first, then Top theme bar last so docking reserves 46px cleanly
            Controls.Add(authViewPanel);
            Controls.Add(mainMenuPanel);
            Controls.Add(hostViewPanel);
            Controls.Add(connectViewPanel);
            Controls.Add(chatViewPanel);
            Controls.Add(topThemeBar);

            ShowOnlyView(authViewPanel);
            ThemeManager.ApplyToForm(this);

            Load += OnFormLoad;
            FormClosing += OnMainFormClosing;
        }

        private void BuildTopThemeBar()
        {
            topThemeBar.Dock = DockStyle.Top;
            topThemeBar.Height = 46;
            topThemeBar.Tag = "primary";
            topThemeBar.BackColor = ThemeManager.Current.BgPrimary;
            topThemeBar.Padding = new Padding(12, 6, 16, 4);

            ContextMenuStrip themeMenu = ThemeManager.BuildThemeMenu(this, selectedPalette =>
            {
                ApplySelectedTheme(selectedPalette, true);
            });

            themeButton.Text = "Theme: " + ThemeManager.Current.Name + " ▾";
            themeButton.Font = new Font("Segoe UI", 9.0f, FontStyle.Bold);
            themeButton.Dock = DockStyle.Right;
            themeButton.Width = 158;
            themeButton.Role = ButtonRole.Default;
            themeButton.Click += (sender, e) =>
            {
                themeMenu.Show(themeButton, new Point(0, themeButton.Height));
            };

            topThemeBar.Controls.Add(themeButton);
        }

        private void ShowOnlyView(Panel target)
        {
            authViewPanel.Visible = (target == authViewPanel);
            mainMenuPanel.Visible = (target == mainMenuPanel);
            hostViewPanel.Visible = (target == hostViewPanel);
            connectViewPanel.Visible = (target == connectViewPanel);
            chatViewPanel.Visible = (target == chatViewPanel);
        }

        private void OnFormLoad(object? sender, EventArgs e)
        {
            int passed = BridgeFail;

            try
            {
                passed = Chat_RunSelfTests();
                bridgeLoaded = true;
            }
            catch (Exception ex)
            {
                MessageBox.Show(
                    "Could not load EncryptedChatBridge.dll:\n" + ex.Message,
                    "Bridge Error",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Error);
                Close();
                return;
            }

            if (passed != BridgeOk)
            {
                MessageBox.Show(
                    "Startup cryptographic or database self-test FAILED!",
                    "Security Self-Test Failed",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Error);
                Close();
                return;
            }

            securityBadge.Tag = "success";
            securityBadge.Text = "● Self-Tests PASSED (AES-256 | GCM | CNG | SQLite)";
            securityBadge.ForeColor = ThemeManager.Current.AccentSuccess;
            RefreshUserList();
        }

        private void OnMainFormClosing(object? sender, FormClosingEventArgs e)
        {
            StopReceiveLoop();

            if (bridgeLoaded)
            {
                try
                {
                    Chat_Disconnect();
                    Chat_CloseDatabase();
                }
                catch
                {
                    // Ignore cleanup errors during shutdown
                }
            }
        }

        // =====================================================================
        // THEME PERSISTENCE & LIVE CHAT RE-COLORING
        // =====================================================================

        private void ApplySelectedTheme(ThemePalette palette, bool saveToDb)
        {
            ThemeManager.SetTheme(palette, this);
            themeButton.Text = "Theme: " + palette.Name + " ▾";
            RerenderChatMessages();

            if (saveToDb && bridgeLoaded && userSignedIn)
            {
                Chat_SetSetting(ThemeSettingKey, ThemeManager.Serialize(palette));
            }
        }

        private void LoadUserThemeFromDb()
        {
            StringBuilder rawTheme = new StringBuilder(NameBufferSize);
            if (Chat_GetSetting(ThemeSettingKey, rawTheme, rawTheme.Capacity) == BridgeOk)
            {
                ApplySelectedTheme(ThemeManager.Deserialize(rawTheme.ToString()), false);
            }
            else
            {
                ApplySelectedTheme(ThemeManager.CreateDark(), false);
            }
        }

        private static Color ResolveColorKind(string kind)
        {
            ThemePalette p = ThemeManager.Current;

            if (kind == "sent")
            {
                return p.TextSent;
            }
            else if (kind == "peer")
            {
                return p.TextPeer;
            }
            else if (kind == "success")
            {
                return p.AccentSuccess;
            }
            else if (kind == "warning")
            {
                return p.AccentWarning;
            }
            else if (kind == "danger")
            {
                return p.AccentDangerHover;
            }
            else if (kind == "secondary")
            {
                return p.TextSecondary;
            }

            return p.TextPrimary;
        }

        private void RerenderChatMessages()
        {
            ThemePalette p = ThemeManager.Current;
            chatMessagesBox.Clear();

            for (int i = 0; i < displayedEntries.Count; i++)
            {
                ChatDisplayEntry entry = displayedEntries[i];
                if (entry.IsRawHeading)
                {
                    AppendRawColored(chatMessagesBox, entry.Message + "\r\n", p.TextSecondary, true);
                }
                else if (entry.IsSystem)
                {
                    AppendRawColored(chatMessagesBox, "[" + entry.Timestamp + "]", p.TextSecondary, false);
                    AppendRawColored(chatMessagesBox, "[" + entry.Sender + "] ", ResolveColorKind(entry.ColorKind), true);
                    AppendRawColored(chatMessagesBox, entry.Message + "\r\n", p.TextPrimary, false);
                }
                else
                {
                    AppendRawColored(chatMessagesBox, "[" + entry.Timestamp + "]", p.TextSecondary, false);
                    AppendRawColored(chatMessagesBox, "[" + entry.Sender + "]: ", ResolveColorKind(entry.ColorKind), true);
                    AppendRawColored(chatMessagesBox, entry.Message + "\r\n", p.TextPrimary, false);
                }
            }
        }

        // =====================================================================
        // VIEW 1: USER PROFILE (SIGN IN / CREATE NEW USER)
        // =====================================================================

        private void BuildAuthView()
        {
            authViewPanel.Dock = DockStyle.Fill;
            authViewPanel.Tag = "primary";

            Label title = new Label();
            title.Text = "ENCRYPTED P2P CHAT";
            title.Font = new Font("Segoe UI", 22.0f, FontStyle.Bold);
            title.TextAlign = ContentAlignment.MiddleCenter;
            title.Dock = DockStyle.Top;
            title.Height = 60;

            securityBadge.Tag = "warning";
            securityBadge.Text = "● Running startup security checks...";
            securityBadge.Font = new Font("Segoe UI", 9.5f, FontStyle.Bold);
            securityBadge.TextAlign = ContentAlignment.MiddleCenter;
            securityBadge.Dock = DockStyle.Top;
            securityBadge.Height = 28;

            RoundedPanel card = new RoundedPanel();
            card.Role = PanelRole.Surface;
            card.Size = new Size(540, 420);

            Label listTitle = new Label();
            listTitle.Text = "Select Existing User Profile";
            listTitle.Font = new Font("Segoe UI", 11.5f, FontStyle.Bold);
            listTitle.Location = new Point(24, 18);
            listTitle.AutoSize = true;

            userListBox.Location = new Point(24, 48);
            userListBox.Size = new Size(492, 130);
            userListBox.BorderStyle = BorderStyle.FixedSingle;
            userListBox.Font = new Font("Segoe UI", 11.0f);
            userListBox.DoubleClick += (sender, e) => HandleSignInSelectedUser();

            PopButton signInBtn = new PopButton();
            signInBtn.Role = ButtonRole.Primary;
            signInBtn.Text = "1. Sign In";
            signInBtn.Size = new Size(238, 44);
            signInBtn.Location = new Point(24, 192);
            signInBtn.Click += (sender, e) => HandleSignInSelectedUser();

            PopButton toggleNewUserBtn = new PopButton();
            toggleNewUserBtn.Role = ButtonRole.Default;
            toggleNewUserBtn.Text = "2. Create New User";
            toggleNewUserBtn.Size = new Size(238, 44);
            toggleNewUserBtn.Location = new Point(278, 192);
            toggleNewUserBtn.Click += (sender, e) =>
            {
                newUserInlinePanel.Visible = !newUserInlinePanel.Visible;
                authStatusLabel.Text = "";
                if (newUserInlinePanel.Visible)
                {
                    newUsernameBox.InnerBox.Focus();
                }
            };

            newUserInlinePanel.Role = PanelRole.Sidebar;
            newUserInlinePanel.Size = new Size(492, 92);
            newUserInlinePanel.Location = new Point(24, 246);
            newUserInlinePanel.Visible = false;

            Label newUserLabel = new Label();
            newUserLabel.Tag = "secondary";
            newUserLabel.Text = "New username (1-32 chars: letters, digits, _, -):";
            newUserLabel.Font = new Font("Segoe UI", 9.0f);
            newUserLabel.Location = new Point(12, 10);
            newUserLabel.AutoSize = true;

            newUsernameBox.Size = new Size(344, 38);
            newUsernameBox.Location = new Point(12, 38);

            PopButton createConfirmBtn = new PopButton();
            createConfirmBtn.Role = ButtonRole.Primary;
            createConfirmBtn.Text = "Create";
            createConfirmBtn.Size = new Size(112, 38);
            createConfirmBtn.Location = new Point(366, 38);
            createConfirmBtn.Click += (sender, e) => HandleCreateNewUser();

            newUsernameBox.InnerBox.KeyDown += (sender, e) =>
            {
                if (e.KeyCode == Keys.Enter)
                {
                    e.SuppressKeyPress = true;
                    HandleCreateNewUser();
                }
            };

            newUserInlinePanel.Controls.Add(newUserLabel);
            newUserInlinePanel.Controls.Add(newUsernameBox);
            newUserInlinePanel.Controls.Add(createConfirmBtn);

            authStatusLabel.Tag = "danger";
            authStatusLabel.Text = "";
            authStatusLabel.Font = new Font("Segoe UI", 9.0f, FontStyle.Bold);
            authStatusLabel.Location = new Point(24, 344);
            authStatusLabel.Size = new Size(492, 22);

            PopButton exitBtn = new PopButton();
            exitBtn.Role = ButtonRole.Danger;
            exitBtn.Text = "3. Exit";
            exitBtn.Size = new Size(492, 42);
            exitBtn.Location = new Point(24, 368);
            exitBtn.Click += (sender, e) => Close();

            card.Controls.Add(listTitle);
            card.Controls.Add(userListBox);
            card.Controls.Add(signInBtn);
            card.Controls.Add(toggleNewUserBtn);
            card.Controls.Add(newUserInlinePanel);
            card.Controls.Add(authStatusLabel);
            card.Controls.Add(exitBtn);

            authViewPanel.Resize += (sender, e) => CenterCard(authViewPanel, card, 102);

            authViewPanel.Controls.Add(card);
            authViewPanel.Controls.Add(securityBadge);
            authViewPanel.Controls.Add(title);
        }

        private void RefreshUserList()
        {
            userListBox.Items.Clear();
            StringBuilder usersBuffer = new StringBuilder(TextBufferSize);

            if (Chat_GetUsers(usersBuffer, usersBuffer.Capacity) != BridgeOk)
            {
                return;
            }

            string raw = usersBuffer.ToString().Trim();
            if (string.IsNullOrEmpty(raw))
            {
                return;
            }

            string[] lines = raw.Split('\n');
            for (int i = 0; i < lines.Length; i++)
            {
                string name = lines[i].Trim();
                if (!string.IsNullOrEmpty(name))
                {
                    userListBox.Items.Add(name);
                }
            }

            if (userListBox.Items.Count > 0)
            {
                userListBox.SelectedIndex = 0;
            }
        }

        private void HandleSignInSelectedUser()
        {
            if (userListBox.SelectedItem == null)
            {
                authStatusLabel.Text = "No existing user selected. Click 'Create New User' first.";
                return;
            }

            string username = userListBox.SelectedItem.ToString() ?? "";
            if (Chat_OpenUserProfile(username, 0) != BridgeOk)
            {
                authStatusLabel.Text = "Failed to open database for '" + username + "'.";
                return;
            }

            authStatusLabel.Text = "";
            newUserInlinePanel.Visible = false;
            SwitchToMainMenu();
        }

        private void HandleCreateNewUser()
        {
            string username = newUsernameBox.Text.Trim();
            if (!IsValidUsername(username))
            {
                authStatusLabel.Text = "Invalid username. Use 1-32 letters, digits, '_' or '-'.";
                return;
            }

            if (Chat_UserExists(username) == BridgeOk)
            {
                authStatusLabel.Text = "User '" + username + "' already exists. Select it or pick another name.";
                return;
            }

            if (Chat_OpenUserProfile(username, 1) != BridgeOk)
            {
                authStatusLabel.Text = "Could not create user profile.";
                return;
            }

            newUsernameBox.InnerBox.Clear();
            newUserInlinePanel.Visible = false;
            authStatusLabel.Text = "";
            SwitchToMainMenu();
        }

        // =====================================================================
        // VIEW 2: MAIN MENU (HOST / CONNECT / SWITCH USER / EXIT)
        // =====================================================================

        private void BuildMainMenuView()
        {
            mainMenuPanel.Dock = DockStyle.Fill;
            mainMenuPanel.Tag = "primary";

            Label title = new Label();
            title.Text = "ENCRYPTED P2P CHAT";
            title.Font = new Font("Segoe UI", 22.0f, FontStyle.Bold);
            title.TextAlign = ContentAlignment.MiddleCenter;
            title.Dock = DockStyle.Top;
            title.Height = 60;

            identityLabel.Tag = "success";
            identityLabel.Text = "● Signed in";
            identityLabel.Font = new Font("Segoe UI", 10.5f, FontStyle.Bold);
            identityLabel.TextAlign = ContentAlignment.MiddleCenter;
            identityLabel.Dock = DockStyle.Top;
            identityLabel.Height = 30;

            RoundedPanel menuCard = new RoundedPanel();
            menuCard.Role = PanelRole.Surface;
            menuCard.Size = new Size(380, 300);

            PopButton hostBtn = new PopButton();
            hostBtn.Role = ButtonRole.Primary;
            hostBtn.Text = "1. Host";
            hostBtn.Size = new Size(320, 48);
            hostBtn.Location = new Point(30, 26);
            hostBtn.Click += (sender, e) => OpenHostView();

            PopButton connectBtn = new PopButton();
            connectBtn.Role = ButtonRole.Default;
            connectBtn.Text = "2. Connect";
            connectBtn.Size = new Size(320, 48);
            connectBtn.Location = new Point(30, 88);
            connectBtn.Click += (sender, e) => OpenConnectView();

            PopButton switchUserBtn = new PopButton();
            switchUserBtn.Role = ButtonRole.Default;
            switchUserBtn.Text = "Switch User";
            switchUserBtn.Size = new Size(320, 46);
            switchUserBtn.Location = new Point(30, 152);
            switchUserBtn.Click += (sender, e) => SwitchToAuthView();

            PopButton exitBtn = new PopButton();
            exitBtn.Role = ButtonRole.Danger;
            exitBtn.Text = "3. Exit";
            exitBtn.Size = new Size(320, 46);
            exitBtn.Location = new Point(30, 214);
            exitBtn.Click += (sender, e) => Close();

            menuCard.Controls.Add(hostBtn);
            menuCard.Controls.Add(connectBtn);
            menuCard.Controls.Add(switchUserBtn);
            menuCard.Controls.Add(exitBtn);

            mainMenuPanel.Resize += (sender, e) => CenterCard(mainMenuPanel, menuCard, 110);

            mainMenuPanel.Controls.Add(menuCard);
            mainMenuPanel.Controls.Add(identityLabel);
            mainMenuPanel.Controls.Add(title);
        }

        private void SwitchToMainMenu()
        {
            StringBuilder myName = new StringBuilder(NameBufferSize);
            if (Chat_GetMyDisplayName(myName, myName.Capacity) == BridgeOk)
            {
                identityLabel.Text = "● Signed in as: " + myName.ToString();
            }

            if (!userSignedIn)
            {
                userSignedIn = true;
                LoadUserThemeFromDb();
            }

            ShowOnlyView(mainMenuPanel);
        }

        private void SwitchToAuthView()
        {
            userSignedIn = false;
            Chat_CloseDatabase();
            RefreshUserList();
            authStatusLabel.Text = "";
            ShowOnlyView(authViewPanel);
        }

        // =====================================================================
        // VIEW 3: HOST SESSION
        // =====================================================================

        private void BuildHostView()
        {
            hostViewPanel.Dock = DockStyle.Fill;
            hostViewPanel.Tag = "primary";

            Label title = new Label();
            title.Text = "HOST SESSION";
            title.Font = new Font("Segoe UI", 20.0f, FontStyle.Bold);
            title.TextAlign = ContentAlignment.MiddleCenter;
            title.Dock = DockStyle.Top;
            title.Height = 60;

            RoundedPanel card = new RoundedPanel();
            card.Role = PanelRole.Surface;
            card.Size = new Size(520, 250);

            Label portPrompt = new Label();
            portPrompt.Tag = "secondary";
            portPrompt.Text = "Enter Port to listen on (1-65535, or 0 for default 8080):";
            portPrompt.Font = new Font("Segoe UI", 10.5f);
            portPrompt.Location = new Point(24, 24);
            portPrompt.Size = new Size(472, 46);

            hostPortBox.Text = "0";
            hostPortBox.Size = new Size(160, 40);
            hostPortBox.Location = new Point(24, 78);

            hostStatusLabel.Tag = "warning";
            hostStatusLabel.Text = "";
            hostStatusLabel.Font = new Font("Segoe UI", 9.5f, FontStyle.Bold);
            hostStatusLabel.Location = new Point(24, 132);
            hostStatusLabel.Size = new Size(472, 26);

            hostStartBtn.Role = ButtonRole.Primary;
            hostStartBtn.Text = "Start Hosting";
            hostStartBtn.Size = new Size(160, 44);
            hostStartBtn.Location = new Point(24, 174);

            PopButton backBtn = new PopButton();
            backBtn.Role = ButtonRole.Default;
            backBtn.Text = "Back";
            backBtn.Size = new Size(130, 44);
            backBtn.Location = new Point(196, 174);
            backBtn.Click += (sender, e) =>
            {
                if (hostCallRunning)
                {
                    Chat_Disconnect();
                }

                SwitchToMainMenu();
            };

            hostStartBtn.Click += async (sender, e) => await StartHostAsync();
            hostPortBox.InnerBox.KeyDown += async (sender, e) =>
            {
                if (e.KeyCode == Keys.Enter)
                {
                    e.SuppressKeyPress = true;
                    await StartHostAsync();
                }
            };

            card.Controls.Add(portPrompt);
            card.Controls.Add(hostPortBox);
            card.Controls.Add(hostStatusLabel);
            card.Controls.Add(hostStartBtn);
            card.Controls.Add(backBtn);

            hostViewPanel.Resize += (sender, e) => CenterCard(hostViewPanel, card, 100);

            hostViewPanel.Controls.Add(card);
            hostViewPanel.Controls.Add(title);
        }

        private void OpenHostView()
        {
            hostPortBox.Text = "0";
            hostStatusLabel.Text = "";
            hostStartBtn.Enabled = true;
            hostPortBox.Enabled = true;
            ShowOnlyView(hostViewPanel);
            hostPortBox.InnerBox.Focus();
        }

        private async Task StartHostAsync()
        {
            if (hostCallRunning)
            {
                return;
            }

            string err;
            int port;
            if (!TryGetPort(hostPortBox.Text, out port, out err))
            {
                hostStatusLabel.Tag = "danger";
                hostStatusLabel.ForeColor = ThemeManager.Current.AccentDangerHover;
                hostStatusLabel.Text = err;
                return;
            }

            hostStartBtn.Enabled = false;
            hostPortBox.Enabled = false;
            hostCallRunning = true;
            hostStatusLabel.Tag = "warning";
            hostStatusLabel.ForeColor = ThemeManager.Current.AccentWarning;
            hostStatusLabel.Text = "Waiting for a peer on port " + port + "...";

            int result = await Task.Run(() => Chat_Host(port));
            hostCallRunning = false;

            if (IsDisposed || !hostViewPanel.Visible)
            {
                return;
            }

            if (result == BridgeOk)
            {
                EnterChatView();
            }
            else
            {
                hostStartBtn.Enabled = true;
                hostPortBox.Enabled = true;
                hostStatusLabel.Tag = "danger";
                hostStatusLabel.ForeColor = ThemeManager.Current.AccentDangerHover;
                hostStatusLabel.Text = "Host failed or peer verification rejected.";
            }
        }

        // =====================================================================
        // VIEW 4: CONNECT TO PEER (LOOPBACK HIDES IP ROW)
        // =====================================================================

        private void BuildConnectView()
        {
            connectViewPanel.Dock = DockStyle.Fill;
            connectViewPanel.Tag = "primary";

            Label title = new Label();
            title.Text = "CONNECT TO PEER";
            title.Font = new Font("Segoe UI", 20.0f, FontStyle.Bold);
            title.TextAlign = ContentAlignment.MiddleCenter;
            title.Dock = DockStyle.Top;
            title.Height = 60;

            RoundedPanel card = new RoundedPanel();
            card.Role = PanelRole.Surface;
            card.Size = new Size(520, 355);

            Label targetLabel = new Label();
            targetLabel.Text = "Connection Target";
            targetLabel.Font = new Font("Segoe UI", 11.5f, FontStyle.Bold);
            targetLabel.Location = new Point(24, 18);
            targetLabel.AutoSize = true;

            loopbackToggleBtn.Role = ButtonRole.Toggle;
            loopbackToggleBtn.Text = "1. Loopback (127.0.0.1)";
            loopbackToggleBtn.Size = new Size(230, 42);
            loopbackToggleBtn.Location = new Point(24, 52);
            loopbackToggleBtn.IsSelected = true;

            manualToggleBtn.Role = ButtonRole.Toggle;
            manualToggleBtn.Text = "2. Enter Peer IP & Port";
            manualToggleBtn.Size = new Size(230, 42);
            manualToggleBtn.Location = new Point(266, 52);
            manualToggleBtn.IsSelected = false;

            peerIpRowPanel.Tag = "surface";
            peerIpRowPanel.Location = new Point(24, 108);
            peerIpRowPanel.Size = new Size(472, 46);
            peerIpRowPanel.Visible = false;

            Label ipLabel = new Label();
            ipLabel.Tag = "secondary";
            ipLabel.Text = "Peer IP Address:";
            ipLabel.Location = new Point(0, 10);
            ipLabel.AutoSize = true;

            connectIpBox.Size = new Size(320, 38);
            connectIpBox.Location = new Point(152, 2);

            peerIpRowPanel.Controls.Add(ipLabel);
            peerIpRowPanel.Controls.Add(connectIpBox);

            Label portLabel = new Label();
            portLabel.Tag = "secondary";
            portLabel.Text = "Enter Peer Port (1-65535, or 0 for default 8080):";
            portLabel.Location = new Point(24, 166);
            portLabel.Size = new Size(472, 24);

            connectPortBox.Text = "0";
            connectPortBox.Size = new Size(160, 40);
            connectPortBox.Location = new Point(24, 194);

            connectStatusLabel.Tag = "danger";
            connectStatusLabel.Text = "";
            connectStatusLabel.Font = new Font("Segoe UI", 9.5f, FontStyle.Bold);
            connectStatusLabel.Location = new Point(24, 248);
            connectStatusLabel.Size = new Size(472, 26);

            connectStartBtn.Role = ButtonRole.Primary;
            connectStartBtn.Text = "Connect";
            connectStartBtn.Size = new Size(150, 44);
            connectStartBtn.Location = new Point(24, 286);

            PopButton backBtn = new PopButton();
            backBtn.Role = ButtonRole.Default;
            backBtn.Text = "Back";
            backBtn.Size = new Size(130, 44);
            backBtn.Location = new Point(186, 286);
            backBtn.Click += (sender, e) =>
            {
                if (connectCallRunning)
                {
                    Chat_Disconnect();
                }

                SwitchToMainMenu();
            };

            loopbackToggleBtn.Click += (sender, e) => SetConnectMode(true);
            manualToggleBtn.Click += (sender, e) => SetConnectMode(false);

            connectStartBtn.Click += async (sender, e) => await StartConnectAsync();
            connectPortBox.InnerBox.KeyDown += async (sender, e) =>
            {
                if (e.KeyCode == Keys.Enter)
                {
                    e.SuppressKeyPress = true;
                    await StartConnectAsync();
                }
            };

            card.Controls.Add(targetLabel);
            card.Controls.Add(loopbackToggleBtn);
            card.Controls.Add(manualToggleBtn);
            card.Controls.Add(peerIpRowPanel);
            card.Controls.Add(portLabel);
            card.Controls.Add(connectPortBox);
            card.Controls.Add(connectStatusLabel);
            card.Controls.Add(connectStartBtn);
            card.Controls.Add(backBtn);

            connectViewPanel.Resize += (sender, e) => CenterCard(connectViewPanel, card, 90);

            connectViewPanel.Controls.Add(card);
            connectViewPanel.Controls.Add(title);
        }

        private void SetConnectMode(bool loopback)
        {
            useLoopbackMode = loopback;
            loopbackToggleBtn.IsSelected = loopback;
            manualToggleBtn.IsSelected = !loopback;
            peerIpRowPanel.Visible = !loopback;
            connectStatusLabel.Text = "";
            loopbackToggleBtn.Invalidate();
            manualToggleBtn.Invalidate();

            if (loopback)
            {
                connectPortBox.InnerBox.Focus();
            }
            else
            {
                connectIpBox.InnerBox.Focus();
            }
        }

        private void OpenConnectView()
        {
            connectPortBox.Text = "0";
            connectIpBox.Text = "";
            connectStartBtn.Enabled = true;
            SetConnectMode(true);
            ShowOnlyView(connectViewPanel);
            connectPortBox.InnerBox.Focus();
        }

        private async Task StartConnectAsync()
        {
            if (connectCallRunning)
            {
                return;
            }

            string err;
            int port;
            if (!TryGetPort(connectPortBox.Text, out port, out err))
            {
                connectStatusLabel.Tag = "danger";
                connectStatusLabel.ForeColor = ThemeManager.Current.AccentDangerHover;
                connectStatusLabel.Text = err;
                return;
            }

            string ipAddress = "127.0.0.1";
            if (!useLoopbackMode)
            {
                ipAddress = connectIpBox.Text.Trim();
                if (!IsValidIPv4(ipAddress))
                {
                    connectStatusLabel.Tag = "danger";
                    connectStatusLabel.ForeColor = ThemeManager.Current.AccentDangerHover;
                    connectStatusLabel.Text = "Invalid IPv4 address (example: 192.168.1.10).";
                    return;
                }
            }

            connectStartBtn.Enabled = false;
            connectCallRunning = true;
            connectStatusLabel.Tag = "warning";
            connectStatusLabel.ForeColor = ThemeManager.Current.AccentWarning;
            connectStatusLabel.Text = "Connecting to " + ipAddress + ":" + port + " & verifying identity...";

            int result = await Task.Run(() => Chat_Connect(ipAddress, port));
            connectCallRunning = false;

            if (IsDisposed || !connectViewPanel.Visible)
            {
                return;
            }

            if (result == BridgeOk)
            {
                EnterChatView();
            }
            else
            {
                connectStartBtn.Enabled = true;
                connectStatusLabel.Tag = "danger";
                connectStatusLabel.ForeColor = ThemeManager.Current.AccentDangerHover;
                connectStatusLabel.Text = "Connection failed or peer identity verification failed.";
            }
        }

        // =====================================================================
        // VIEW 5: LIVE CHAT
        // =====================================================================

        private void BuildChatView()
        {
            chatViewPanel.Dock = DockStyle.Fill;
            chatViewPanel.Tag = "primary";

            Panel sideBar = new Panel();
            sideBar.Tag = "sidebar";
            sideBar.Dock = DockStyle.Left;
            sideBar.Width = 268;
            sideBar.Padding = new Padding(16, 16, 16, 18);

            FlowLayoutPanel topSideFlow = new FlowLayoutPanel();
            topSideFlow.Tag = "sidebar";
            topSideFlow.Dock = DockStyle.Fill;
            topSideFlow.FlowDirection = FlowDirection.TopDown;
            topSideFlow.WrapContents = false;

            Label sideBarTitle = new Label();
            sideBarTitle.Text = "ENCRYPTED P2P CHAT";
            sideBarTitle.Font = new Font("Segoe UI", 15.0f, FontStyle.Bold);
            sideBarTitle.AutoSize = true;
            sideBarTitle.MaximumSize = new Size(236, 0);
            sideBarTitle.Margin = new Padding(0, 0, 0, 22);

            Label youCaption = new Label();
            youCaption.Tag = "secondary";
            youCaption.Text = "SIGNED IN AS";
            youCaption.Font = new Font("Segoe UI", 8.5f, FontStyle.Bold);
            youCaption.AutoSize = true;
            youCaption.Margin = new Padding(0, 0, 0, 4);

            chatMyBadge.Text = "-";
            chatMyBadge.Font = new Font("Segoe UI", 12.0f, FontStyle.Bold);
            chatMyBadge.AutoSize = true;
            chatMyBadge.MaximumSize = new Size(236, 0);
            chatMyBadge.Margin = new Padding(0, 0, 0, 18);

            chatStatusLabel.Tag = "success";
            chatStatusLabel.Text = "● Connected (AES-GCM)";
            chatStatusLabel.Font = new Font("Segoe UI", 10.0f, FontStyle.Bold);
            chatStatusLabel.AutoSize = true;
            chatStatusLabel.MaximumSize = new Size(236, 0);
            chatStatusLabel.Margin = new Padding(0, 0, 0, 28);

            PopButton renameBtn = new PopButton();
            renameBtn.Role = ButtonRole.Default;
            renameBtn.Text = "Rename Peer (/name)";
            renameBtn.Size = new Size(236, 46);
            renameBtn.Margin = new Padding(0, 0, 0, 14);
            renameBtn.Click += (sender, e) =>
            {
                renameInlineBar.Visible = !renameInlineBar.Visible;
                if (renameInlineBar.Visible)
                {
                    renameInputBox.Text = "";
                    renameInputBox.InnerBox.Focus();
                }
            };

            PopButton helpBtn = new PopButton();
            helpBtn.Role = ButtonRole.Default;
            helpBtn.Text = "Commands (/help)";
            helpBtn.Size = new Size(236, 46);
            helpBtn.Margin = new Padding(0, 0, 0, 14);
            helpBtn.Click += (sender, e) => ShowChatHelp();

            topSideFlow.Controls.Add(sideBarTitle);
            topSideFlow.Controls.Add(youCaption);
            topSideFlow.Controls.Add(chatMyBadge);
            topSideFlow.Controls.Add(chatStatusLabel);
            topSideFlow.Controls.Add(renameBtn);
            topSideFlow.Controls.Add(helpBtn);

            Panel bottomSidePanel = new Panel();
            bottomSidePanel.Tag = "sidebar";
            bottomSidePanel.Dock = DockStyle.Bottom;
            bottomSidePanel.Height = 114;

            PopButton menuBtn = new PopButton();
            menuBtn.Role = ButtonRole.Default;
            menuBtn.Text = "Main Menu (/menu)";
            menuBtn.Size = new Size(236, 46);
            menuBtn.Location = new Point(0, 6);
            menuBtn.Click += (sender, e) => LeaveChatToMenu();

            PopButton exitBtn = new PopButton();
            exitBtn.Role = ButtonRole.Danger;
            exitBtn.Text = "Exit App (/exit)";
            exitBtn.Size = new Size(236, 46);
            exitBtn.Location = new Point(0, 62);
            exitBtn.Click += (sender, e) => Close();

            bottomSidePanel.Controls.Add(menuBtn);
            bottomSidePanel.Controls.Add(exitBtn);

            sideBar.Controls.Add(topSideFlow);
            sideBar.Controls.Add(bottomSidePanel);

            Panel mainArea = new Panel();
            mainArea.Tag = "primary";
            mainArea.Dock = DockStyle.Fill;
            mainArea.Padding = new Padding(18, 10, 18, 18);

            RoundedPanel headerCard = new RoundedPanel();
            headerCard.Role = PanelRole.Surface;
            headerCard.Dock = DockStyle.Top;
            headerCard.Height = 60;

            chatPeerTitle.Text = "Friend";
            chatPeerTitle.Font = new Font("Segoe UI", 14.5f, FontStyle.Bold);
            chatPeerTitle.Location = new Point(18, 15);
            chatPeerTitle.AutoSize = true;

            headerCard.Controls.Add(chatPeerTitle);

            renameInlineBar.Role = PanelRole.Sidebar;
            renameInlineBar.Dock = DockStyle.Top;
            renameInlineBar.Height = 56;
            renameInlineBar.Padding = new Padding(12, 9, 12, 9);
            renameInlineBar.Visible = false;

            PopButton renameCancelBtn = new PopButton();
            renameCancelBtn.Role = ButtonRole.Default;
            renameCancelBtn.Text = "Cancel";
            renameCancelBtn.Dock = DockStyle.Right;
            renameCancelBtn.Width = 90;
            renameCancelBtn.Click += (sender, e) => renameInlineBar.Visible = false;

            PopButton renameSaveBtn = new PopButton();
            renameSaveBtn.Role = ButtonRole.Primary;
            renameSaveBtn.Text = "Save Name";
            renameSaveBtn.Dock = DockStyle.Right;
            renameSaveBtn.Width = 115;
            renameSaveBtn.Click += (sender, e) =>
            {
                ApplyPeerRename(renameInputBox.Text);
                renameInlineBar.Visible = false;
            };

            renameInputBox.Dock = DockStyle.Fill;
            renameInputBox.InnerBox.KeyDown += (sender, e) =>
            {
                if (e.KeyCode == Keys.Enter)
                {
                    e.SuppressKeyPress = true;
                    ApplyPeerRename(renameInputBox.Text);
                    renameInlineBar.Visible = false;
                }
            };

            renameInlineBar.Controls.Add(renameInputBox);
            renameInlineBar.Controls.Add(renameSaveBtn);
            renameInlineBar.Controls.Add(renameCancelBtn);

            Panel bottomBar = new Panel();
            bottomBar.Tag = "primary";
            bottomBar.Dock = DockStyle.Bottom;
            bottomBar.Height = 56;
            bottomBar.Padding = new Padding(0, 10, 0, 0);

            chatSendBtn.Role = ButtonRole.Primary;
            chatSendBtn.Text = "Send";
            chatSendBtn.Dock = DockStyle.Right;
            chatSendBtn.Width = 110;
            chatSendBtn.Click += (sender, e) => SendCurrentChatInput();

            Panel inputSpacer = new Panel();
            inputSpacer.Tag = "primary";
            inputSpacer.Dock = DockStyle.Right;
            inputSpacer.Width = 10;

            chatInputBox.Dock = DockStyle.Fill;
            chatInputBox.InnerBox.KeyDown += (sender, e) =>
            {
                if (e.KeyCode == Keys.Enter)
                {
                    e.SuppressKeyPress = true;
                    SendCurrentChatInput();
                }
            };

            bottomBar.Controls.Add(chatInputBox);
            bottomBar.Controls.Add(inputSpacer);
            bottomBar.Controls.Add(chatSendBtn);

            RoundedPanel chatCard = new RoundedPanel();
            chatCard.Role = PanelRole.Surface;
            chatCard.Dock = DockStyle.Fill;
            chatCard.Padding = new Padding(14);

            Panel topSpacer = new Panel();
            topSpacer.Tag = "primary";
            topSpacer.Dock = DockStyle.Top;
            topSpacer.Height = 10;

            chatMessagesBox.Dock = DockStyle.Fill;
            chatMessagesBox.ReadOnly = true;
            chatMessagesBox.BorderStyle = BorderStyle.None;
            chatMessagesBox.Font = new Font("Consolas", 10.5f);

            chatCard.Controls.Add(chatMessagesBox);

            mainArea.Controls.Add(chatCard);
            mainArea.Controls.Add(topSpacer);
            mainArea.Controls.Add(bottomBar);
            mainArea.Controls.Add(renameInlineBar);
            mainArea.Controls.Add(headerCard);

            chatViewPanel.Controls.Add(mainArea);
            chatViewPanel.Controls.Add(sideBar);
        }

        private void EnterChatView()
        {
            StopReceiveLoop();

            StringBuilder myIdentity = new StringBuilder(NameBufferSize);
            Chat_GetMyDisplayName(myIdentity, myIdentity.Capacity);
            chatMyBadge.Text = myIdentity.ToString();

            chatPeerTitle.Text = GetCurrentPeerName();
            chatStatusLabel.Tag = "success";
            chatStatusLabel.Text = "● Connected (AES-GCM)";
            chatStatusLabel.ForeColor = ThemeManager.Current.AccentSuccess;
            chatSendBtn.Enabled = true;
            chatInputBox.Enabled = true;
            chatInputBox.InnerBox.Clear();
            renameInlineBar.Visible = false;

            displayedEntries.Clear();
            chatMessagesBox.Clear();

            AppendSystemLine(
                "INFO",
                "Secure link established with " + chatPeerTitle.Text + "! (type /help or use sidebar)",
                "success");

            LoadChatHistoryIntoBox(chatPeerTitle.Text);

            ShowOnlyView(chatViewPanel);
            chatInputBox.InnerBox.Focus();

            StartReceiveLoop();
        }

        private void LeaveChatToMenu()
        {
            StopReceiveLoop();
            Chat_Disconnect();
            SwitchToMainMenu();
        }

        private void StartReceiveLoop()
        {
            receiveCancellation = new CancellationTokenSource();
            CancellationToken token = receiveCancellation.Token;

            Task.Run(() =>
            {
                while (!token.IsCancellationRequested)
                {
                    StringBuilder tsBuffer = new StringBuilder(TimestampBufferSize);
                    StringBuilder msgBuffer = new StringBuilder(TextBufferSize);

                    int result = Chat_ReceiveMessage(
                        tsBuffer,
                        tsBuffer.Capacity,
                        msgBuffer,
                        msgBuffer.Capacity);

                    if (result == BridgeNoNewMsg)
                    {
                        continue;
                    }

                    if (result != BridgeOk)
                    {
                        if (!token.IsCancellationRequested && !IsDisposed)
                        {
                            try
                            {
                                BeginInvoke(new Action(() =>
                                {
                                    if (!IsDisposed && chatViewPanel.Visible && !token.IsCancellationRequested)
                                    {
                                        chatStatusLabel.Tag = "danger";
                                        chatStatusLabel.Text = "● Disconnected";
                                        chatStatusLabel.ForeColor = ThemeManager.Current.AccentDangerHover;
                                        chatSendBtn.Enabled = false;
                                        chatInputBox.Enabled = false;
                                        AppendSystemLine("WARN", "Connection lost.", "warning");
                                    }
                                }));
                            }
                            catch (InvalidOperationException)
                            {
                            }
                        }

                        break;
                    }

                    string livePeer = GetCurrentPeerName();
                    if (!token.IsCancellationRequested && !IsDisposed)
                    {
                        try
                        {
                            BeginInvoke(new Action(() =>
                            {
                                if (!chatMessagesBox.IsDisposed && chatViewPanel.Visible)
                                {
                                    chatPeerTitle.Text = livePeer;
                                    AppendChatLine(tsBuffer.ToString(), livePeer, msgBuffer.ToString(), "peer");
                                }
                            }));
                        }
                        catch (InvalidOperationException)
                        {
                            break;
                        }
                    }
                }
            }, token);
        }

        private void StopReceiveLoop()
        {
            if (receiveCancellation != null)
            {
                receiveCancellation.Cancel();
                receiveCancellation.Dispose();
                receiveCancellation = null;
            }
        }

        private void ApplyPeerRename(string newName)
        {
            string trimmed = newName.Trim();
            if (string.IsNullOrEmpty(trimmed))
            {
                AppendSystemLine("WARN", "Usage: /name <nickname>", "warning");
                return;
            }

            if (Chat_SetPeerName(trimmed) == BridgeOk)
            {
                chatPeerTitle.Text = GetCurrentPeerName();
                AppendSystemLine("INFO", "Peer saved as: " + trimmed, "success");
            }
            else
            {
                AppendSystemLine("ERROR", "Could not save peer name.", "danger");
            }
        }

        private void ShowChatHelp()
        {
            AppendSystemLine(
                "INFO",
                "Commands: /name <nickname> | /menu | /exit | /help",
                "secondary");
        }

        private void SendCurrentChatInput()
        {
            string text = chatInputBox.Text.Trim();
            if (string.IsNullOrEmpty(text))
            {
                return;
            }

            if (text[0] == CommandPrefix)
            {
                chatInputBox.InnerBox.Clear();

                if (text == CmdMenu)
                {
                    LeaveChatToMenu();
                    return;
                }
                else if (text == CmdExit)
                {
                    Close();
                    return;
                }
                else if (text == CmdHelp)
                {
                    ShowChatHelp();
                    return;
                }
                else if (text.StartsWith(CmdNamePrefix, StringComparison.Ordinal))
                {
                    ApplyPeerRename(text.Substring(CmdNamePrefix.Length));
                    return;
                }
                else
                {
                    AppendSystemLine("WARN", "Unknown command. Type /help for available commands.", "warning");
                    return;
                }
            }

            StringBuilder tsBuffer = new StringBuilder(TimestampBufferSize);
            if (Chat_SendMessage(text, tsBuffer, tsBuffer.Capacity) == BridgeOk)
            {
                AppendChatLine(tsBuffer.ToString(), "SENT  ", text, "sent");
                chatInputBox.InnerBox.Clear();
                chatInputBox.InnerBox.Focus();
            }
            else
            {
                AppendSystemLine("ERROR", "Send failed.", "danger");
            }
        }

        // =====================================================================
        // SHARED LAYOUT, HISTORY, FORMATTING & VALIDATION HELPERS
        // =====================================================================

        private static void CenterCard(Panel container, Control card, int topOffset)
        {
            card.Left = Math.Max(16, (container.ClientSize.Width - card.Width) / 2);
            card.Top = Math.Max(topOffset, (container.ClientSize.Height - card.Height + topOffset) / 2 - 20);
        }

        private static string GetCurrentPeerName()
        {
            StringBuilder buffer = new StringBuilder(NameBufferSize);
            if (Chat_GetPeerDisplayName(buffer, buffer.Capacity) == BridgeOk)
            {
                return buffer.ToString();
            }

            return "Friend";
        }

        private void LoadChatHistoryIntoBox(string peerName)
        {
            int count = Chat_LoadRecentHistoryCount();
            if (count <= 0)
            {
                return;
            }

            AppendHeadingLine("--- Previous Chat History ---");

            for (int i = 0; i < count; i++)
            {
                int direction;
                StringBuilder ts = new StringBuilder(TimestampBufferSize);
                StringBuilder content = new StringBuilder(TextBufferSize);

                if (Chat_GetHistoryItem(i, out direction, ts, ts.Capacity, content, content.Capacity) == BridgeOk)
                {
                    bool isSent = (direction == MsgDirectionSent);
                    string senderLabel = isSent ? "SENT  " : peerName;
                    string colorKind = isSent ? "sent" : "peer";
                    AppendChatLine(ts.ToString(), senderLabel, content.ToString(), colorKind);
                }
            }

            AppendHeadingLine("--- Live Chat ---");
        }

        private void AppendHeadingLine(string heading)
        {
            displayedEntries.Add(new ChatDisplayEntry
            {
                IsRawHeading = true,
                Message = heading
            });

            AppendRawColored(chatMessagesBox, heading + "\r\n", ThemeManager.Current.TextSecondary, true);
        }

        private void AppendChatLine(string timestamp, string sender, string message, string colorKind)
        {
            displayedEntries.Add(new ChatDisplayEntry
            {
                IsRawHeading = false,
                IsSystem = false,
                Timestamp = timestamp,
                Sender = sender,
                Message = message,
                ColorKind = colorKind
            });

            ThemePalette p = ThemeManager.Current;
            AppendRawColored(chatMessagesBox, "[" + timestamp + "]", p.TextSecondary, false);
            AppendRawColored(chatMessagesBox, "[" + sender + "]: ", ResolveColorKind(colorKind), true);
            AppendRawColored(chatMessagesBox, message + "\r\n", p.TextPrimary, false);
        }

        private void AppendSystemLine(string tag, string message, string colorKind)
        {
            string ts = DateTime.Now.ToString("yy-MM-dd HH:mm:ss");
            displayedEntries.Add(new ChatDisplayEntry
            {
                IsRawHeading = false,
                IsSystem = true,
                Timestamp = ts,
                Sender = tag,
                Message = message,
                ColorKind = colorKind
            });

            ThemePalette p = ThemeManager.Current;
            AppendRawColored(chatMessagesBox, "[" + ts + "]", p.TextSecondary, false);
            AppendRawColored(chatMessagesBox, "[" + tag + "] ", ResolveColorKind(colorKind), true);
            AppendRawColored(chatMessagesBox, message + "\r\n", p.TextPrimary, false);
        }

        private static void AppendRawColored(RichTextBox box, string text, Color color, bool bold)
        {
            box.SelectionStart = box.TextLength;
            box.SelectionLength = 0;
            box.SelectionColor = color;
            box.SelectionFont = new Font(box.Font, bold ? FontStyle.Bold : FontStyle.Regular);
            box.AppendText(text);
            box.ScrollToCaret();
        }

        private static bool IsValidUsername(string username)
        {
            if (username.Length < MinUsernameLen || username.Length > MaxUsernameLen)
            {
                return false;
            }

            for (int i = 0; i < username.Length; i++)
            {
                char c = username[i];
                bool ok = (c >= 'a' && c <= 'z') ||
                          (c >= 'A' && c <= 'Z') ||
                          (c >= '0' && c <= '9') ||
                          c == '_' ||
                          c == '-';

                if (!ok)
                {
                    return false;
                }
            }

            return true;
        }

        private static bool TryGetPort(string text, out int port, out string errorMsg)
        {
            errorMsg = "";

            if (!int.TryParse(text.Trim(), out port))
            {
                errorMsg = "Invalid input. Please enter a numeric port.";
                return false;
            }

            if (port == 0)
            {
                port = DefaultPort;
                return true;
            }

            if (port < MinPort || port > MaxPort)
            {
                errorMsg = "Invalid port. Enter a number between 1 and 65535.";
                return false;
            }

            return true;
        }

        private static bool IsValidIPv4(string ip)
        {
            string[] parts = ip.Split('.');

            if (parts.Length != 4)
            {
                return false;
            }

            for (int i = 0; i < parts.Length; i++)
            {
                if (parts[i].Length == 0 || parts[i].Length > 3)
                {
                    return false;
                }

                if (parts[i].Length > 1 && parts[i][0] == '0')
                {
                    return false;
                }

                for (int j = 0; j < parts[i].Length; j++)
                {
                    if (parts[i][j] < '0' || parts[i][j] > '9')
                    {
                        return false;
                    }
                }

                int octet;
                if (!int.TryParse(parts[i], out octet) || octet < 0 || octet > 255)
                {
                    return false;
                }
            }

            return true;
        }
    }
}