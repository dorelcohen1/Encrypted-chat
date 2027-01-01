using System;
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
        [DllImport("EncryptedChatBridge.dll",
            EntryPoint = "Chat_Host",
            CallingConvention = CallingConvention.Cdecl,
            ExactSpelling = true)]
        private static extern int Chat_Host(int port);

        [DllImport("EncryptedChatBridge.dll",
            EntryPoint = "Chat_Connect",
            CallingConvention = CallingConvention.Cdecl,
            CharSet = CharSet.Unicode,
            ExactSpelling = true)]
        private static extern int Chat_Connect(string ip, int port);

        [DllImport("EncryptedChatBridge.dll",
            EntryPoint = "Chat_SendMessage",
            CallingConvention = CallingConvention.Cdecl,
            CharSet = CharSet.Unicode,
            ExactSpelling = true)]
        private static extern int Chat_SendMessage(string message);

        [DllImport("EncryptedChatBridge.dll",
            EntryPoint = "Chat_ReceiveMessage",
            CallingConvention = CallingConvention.Cdecl,
            CharSet = CharSet.Unicode,
            ExactSpelling = true)]
        private static extern int Chat_ReceiveMessage(
            StringBuilder output,
            int outputSize);

        [DllImport("EncryptedChatBridge.dll",
            EntryPoint = "Chat_IsConnected",
            CallingConvention = CallingConvention.Cdecl,
            ExactSpelling = true)]
        private static extern int Chat_IsConnected();

        [DllImport("EncryptedChatBridge.dll",
            EntryPoint = "Chat_Disconnect",
            CallingConvention = CallingConvention.Cdecl,
            ExactSpelling = true)]
        private static extern void Chat_Disconnect();

        public Form1()
        {
            InitializeComponent();

            Text = "Encrypted-chat";
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new Size(500, 350);
            BackColor = Color.WhiteSmoke;
            MaximizeBox = false;

            Label title = new Label();
            title.Text = "ENCRYPTED P2P CHAT";
            title.Font = new Font("Arial", 18, FontStyle.Bold);
            title.TextAlign = ContentAlignment.MiddleCenter;
            title.Size = new Size(500, 50);
            title.Location = new Point(0, 40);

            Button hostButton = new Button();
            hostButton.Text = "1. Host";
            hostButton.Font = new Font("Arial", 12);
            hostButton.Size = new Size(200, 40);
            hostButton.Location = new Point(150, 120);
            hostButton.Click += (sender, e) => OpenHostWindow();

            Button connectButton = new Button();
            connectButton.Text = "2. Connect";
            connectButton.Font = new Font("Arial", 12);
            connectButton.Size = new Size(200, 40);
            connectButton.Location = new Point(150, 180);
            connectButton.Click += (sender, e) => OpenConnectWindow();

            Button exitButton = new Button();
            exitButton.Text = "3. Exit";
            exitButton.Font = new Font("Arial", 12);
            exitButton.Size = new Size(200, 40);
            exitButton.Location = new Point(150, 240);
            exitButton.Click += (sender, e) => Close();

            Controls.Add(title);
            Controls.Add(hostButton);
            Controls.Add(connectButton);
            Controls.Add(exitButton);
        }

        private void OpenHostWindow()
        {
            Form hostForm = new Form();
            hostForm.Text = "Host";
            hostForm.StartPosition = FormStartPosition.CenterParent;
            hostForm.ClientSize = new Size(430, 210);
            hostForm.FormBorderStyle = FormBorderStyle.FixedDialog;
            hostForm.MaximizeBox = false;

            Label portPrompt = new Label();
            portPrompt.Text =
                "Enter Port to listen on (1-65535, or 0 for default 8080):";
            portPrompt.Font = new Font("Arial", 10);
            portPrompt.Size = new Size(400, 45);
            portPrompt.Location = new Point(15, 15);

            TextBox portBox = new TextBox();
            portBox.Text = "0";
            portBox.Font = new Font("Arial", 12);
            portBox.Size = new Size(100, 25);
            portBox.Location = new Point(15, 65);

            Label waitStatus = new Label();
            waitStatus.Text = "";
            waitStatus.Font = new Font("Arial", 10);
            waitStatus.ForeColor = Color.DarkGreen;
            waitStatus.Size = new Size(400, 25);
            waitStatus.Location = new Point(15, 105);

            Button hostButton = new Button();
            hostButton.Text = "Host";
            hostButton.Size = new Size(100, 35);
            hostButton.Location = new Point(15, 150);

            Button backButton = new Button();
            backButton.Text = "Back";
            backButton.Size = new Size(100, 35);
            backButton.Location = new Point(125, 150);
            backButton.Click += (sender, e) => hostForm.Close();

            bool hostCallRunning = false;

            hostForm.FormClosing += (sender, e) =>
            {
                if (hostCallRunning)
                {
                    Chat_Disconnect();
                }
            };

            hostButton.Click += async (sender, e) =>
            {
                int port;

                if (!TryGetPort(portBox.Text, out port))
                {
                    return;
                }

                hostButton.Enabled = false;
                backButton.Enabled = false;
                hostCallRunning = true;

                waitStatus.Text =
                    "Waiting for a friend on port " + port + "...";

                int result = await Task.Run(() => Chat_Host(port));

                hostCallRunning = false;

                if (hostForm.IsDisposed)
                {
                    return;
                }

                if (result == 1)
                {
                    hostForm.Hide();
                    OpenChatWindow();
                    hostForm.Close();
                }
                else
                {
                    hostButton.Enabled = true;
                    backButton.Enabled = true;
                    waitStatus.Text = "Connection failed.";
                }
            };

            hostForm.Controls.Add(portPrompt);
            hostForm.Controls.Add(portBox);
            hostForm.Controls.Add(waitStatus);
            hostForm.Controls.Add(hostButton);
            hostForm.Controls.Add(backButton);

            hostForm.ShowDialog(this);
        }

        private void OpenConnectWindow()
        {
            Form connectForm = new Form();
            connectForm.Text = "Connection Target";
            connectForm.StartPosition = FormStartPosition.CenterParent;
            connectForm.ClientSize = new Size(460, 290);
            connectForm.FormBorderStyle = FormBorderStyle.FixedDialog;
            connectForm.MaximizeBox = false;

            Label targetLabel = new Label();
            targetLabel.Text = "Connection Target:";
            targetLabel.Font = new Font("Arial", 11, FontStyle.Bold);
            targetLabel.AutoSize = true;
            targetLabel.Location = new Point(15, 15);

            TextBox ipBox = new TextBox();
            ipBox.Size = new Size(250, 25);
            ipBox.Location = new Point(150, 100);
            ipBox.Enabled = false;

            Button loopbackButton = new Button();
            loopbackButton.Text = "1. Loopback (127.0.0.1)";
            loopbackButton.Size = new Size(200, 35);
            loopbackButton.Location = new Point(20, 50);
            loopbackButton.BackColor = Color.LightSteelBlue;

            Button manualButton = new Button();
            manualButton.Text = "2. Enter Peer IP & Port";
            manualButton.Size = new Size(200, 35);
            manualButton.Location = new Point(230, 50);

            loopbackButton.Click += (sender, e) =>
            {
                ipBox.Enabled = false;
                loopbackButton.BackColor = Color.LightSteelBlue;
                manualButton.BackColor = SystemColors.Control;
            };

            manualButton.Click += (sender, e) =>
            {
                ipBox.Enabled = true;
                ipBox.Focus();
                manualButton.BackColor = Color.LightSteelBlue;
                loopbackButton.BackColor = SystemColors.Control;
            };

            Label ipLabel = new Label();
            ipLabel.Text = "Enter Peer IP:";
            ipLabel.AutoSize = true;
            ipLabel.Location = new Point(20, 105);

            Label portLabel = new Label();
            portLabel.Text =
                "Enter Peer Port (1-65535, or 0 for default 8080):";
            portLabel.Size = new Size(420, 25);
            portLabel.Location = new Point(20, 145);

            TextBox portBox = new TextBox();
            portBox.Text = "0";
            portBox.Size = new Size(100, 25);
            portBox.Location = new Point(20, 175);

            Button connectButton = new Button();
            connectButton.Text = "Connect";
            connectButton.Size = new Size(100, 35);
            connectButton.Location = new Point(20, 225);

            Button backButton = new Button();
            backButton.Text = "Back";
            backButton.Size = new Size(100, 35);
            backButton.Location = new Point(130, 225);
            backButton.Click += (sender, e) => connectForm.Close();

            bool connectCallRunning = false;

            connectForm.FormClosing += (sender, e) =>
            {
                if (connectCallRunning)
                {
                    Chat_Disconnect();
                }
            };

            connectButton.Click += async (sender, e) =>
            {
                int port;

                if (!TryGetPort(portBox.Text, out port))
                {
                    return;
                }

                string ipAddress = "127.0.0.1";

                if (ipBox.Enabled)
                {
                    ipAddress = ipBox.Text.Trim();

                    if (!IsValidIPv4(ipAddress))
                    {
                        MessageBox.Show(
                            "Invalid IP address. Please enter a valid IPv4 address.");
                        return;
                    }
                }

                connectButton.Enabled = false;
                backButton.Enabled = false;
                connectCallRunning = true;

                int result = await Task.Run(
                    () => Chat_Connect(ipAddress, port));

                connectCallRunning = false;

                if (connectForm.IsDisposed)
                {
                    return;
                }

                if (result == 1)
                {
                    connectForm.Hide();
                    OpenChatWindow();
                    connectForm.Close();
                }
                else
                {
                    connectButton.Enabled = true;
                    backButton.Enabled = true;
                    MessageBox.Show("Connection failed.");
                }
            };

            connectForm.Controls.Add(targetLabel);
            connectForm.Controls.Add(loopbackButton);
            connectForm.Controls.Add(manualButton);
            connectForm.Controls.Add(ipLabel);
            connectForm.Controls.Add(ipBox);
            connectForm.Controls.Add(portLabel);
            connectForm.Controls.Add(portBox);
            connectForm.Controls.Add(connectButton);
            connectForm.Controls.Add(backButton);

            connectForm.ShowDialog(this);
        }

        private void OpenChatWindow()
        {
            Form chatForm = new Form();
            chatForm.Text = "ENCRYPTED P2P CHAT";
            chatForm.StartPosition = FormStartPosition.CenterParent;
            chatForm.ClientSize = new Size(800, 500);

            Panel sideBar = new Panel();
            sideBar.BackColor = Color.FromArgb(40, 50, 65);
            sideBar.Location = new Point(0, 0);
            sideBar.Size = new Size(150, 500);

            Label sideBarTitle = new Label();
            sideBarTitle.Text = "ENCRYPTED P2P CHAT";
            sideBarTitle.ForeColor = Color.White;
            sideBarTitle.Font = new Font("Arial", 10, FontStyle.Bold);
            sideBarTitle.TextAlign = ContentAlignment.MiddleCenter;
            sideBarTitle.Size = new Size(145, 45);
            sideBarTitle.Location = new Point(2, 15);

            Button menuButton = new Button();
            menuButton.Text = "menu";
            menuButton.Size = new Size(120, 40);
            menuButton.Location = new Point(15, 80);
            menuButton.Click += (sender, e) => chatForm.Close();

            Button chatExitButton = new Button();
            chatExitButton.Text = "exit";
            chatExitButton.Size = new Size(120, 40);
            chatExitButton.Location = new Point(15, 130);
            chatExitButton.Click += (sender, e) =>
            {
                chatForm.Close();
                Close();
            };

            Label chatTitle = new Label();
            chatTitle.Text = "Friend";
            chatTitle.Font = new Font("Arial", 16, FontStyle.Bold);
            chatTitle.Location = new Point(175, 20);
            chatTitle.Size = new Size(600, 40);

            RichTextBox chatMessages = new RichTextBox();
            chatMessages.ReadOnly = true;
            chatMessages.Font = new Font("Arial", 11);
            chatMessages.Location = new Point(175, 75);
            chatMessages.Size = new Size(590, 320);

            Label messagePrompt = new Label();
            messagePrompt.Text = "[type  ]:";
            messagePrompt.AutoSize = true;
            messagePrompt.Location = new Point(175, 425);

            TextBox messageBox = new TextBox();
            messageBox.Font = new Font("Arial", 11);
            messageBox.Location = new Point(245, 420);
            messageBox.Size = new Size(420, 30);

            Button sendButton = new Button();
            sendButton.Text = "Send";
            sendButton.Location = new Point(680, 418);
            sendButton.Size = new Size(85, 35);

            sendButton.Click += (sender, e) =>
            {
                string message = messageBox.Text.Trim();

                if (message == "")
                {
                    return;
                }

                int result = Chat_SendMessage(message);

                if (result == 1)
                {
                    chatMessages.AppendText(
                        "SENT: " + message + "\r\n");

                    messageBox.Clear();
                    messageBox.Focus();
                }
                else
                {
                    MessageBox.Show("Send failed.");
                }
            };

            CancellationTokenSource receiveCancellation =
                new CancellationTokenSource();

            chatForm.FormClosing += (sender, e) =>
            {
                receiveCancellation.Cancel();
                Chat_Disconnect();
            };

            chatForm.Shown += (sender, e) =>
            {
                Task.Run(() =>
                {
                    while (!receiveCancellation.IsCancellationRequested)
                    {
                        StringBuilder receivedMessage =
                            new StringBuilder(4096);

                        int result = Chat_ReceiveMessage(
                            receivedMessage,
                            receivedMessage.Capacity);

                        if (result != 1)
                        {
                            break;
                        }

                        try
                        {
                            chatForm.BeginInvoke(new Action(() =>
                            {
                                if (!chatMessages.IsDisposed)
                                {
                                    chatMessages.AppendText(
                                        "Friend: " +
                                        receivedMessage.ToString() +
                                        "\r\n");
                                }
                            }));
                        }
                        catch (InvalidOperationException)
                        {
                            break;
                        }
                    }
                });
            };

            sideBar.Controls.Add(sideBarTitle);
            sideBar.Controls.Add(menuButton);
            sideBar.Controls.Add(chatExitButton);

            chatForm.Controls.Add(chatTitle);
            chatForm.Controls.Add(chatMessages);
            chatForm.Controls.Add(messagePrompt);
            chatForm.Controls.Add(messageBox);
            chatForm.Controls.Add(sendButton);
            chatForm.Controls.Add(sideBar);

            sideBar.SendToBack();

            chatForm.ShowDialog(this);
        }

        private bool TryGetPort(string text, out int port)
        {
            if (!int.TryParse(text, out port))
            {
                MessageBox.Show(
                    "Invalid input. Please enter a numeric port.");
                return false;
            }

            if (port == 0)
            {
                port = 8080;
                return true;
            }

            if (port < 1 || port > 65535)
            {
                MessageBox.Show(
                    "Invalid port. Please enter a number between 1 and 65535.");
                return false;
            }

            return true;
        }

        private bool IsValidIPv4(string ip)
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

                if (!int.TryParse(parts[i], out octet))
                {
                    return false;
                }

                if (octet < 0 || octet > 255)
                {
                    return false;
                }
            }

            return true;
        }
    }
}