using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using Windows.ApplicationModel;
using Windows.Foundation;
using Windows.Storage;
using Windows.UI.Notifications;
using Windows.UI.Notifications.Management;
using Windows.UI.Xaml;
using Windows.UI.Xaml.Controls;

namespace IslandNotificationBridge
{
    public sealed partial class MainPage : Page
    {
        private const int MaxNotifications = 30;
        private const ulong MaxIconBytes = 2 * 1024 * 1024;
        private readonly StorageFolder folder = ApplicationData.Current.LocalFolder;
        private readonly UserNotificationListener listener = UserNotificationListener.Current;
        private readonly DispatcherTimer timer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) };
        private bool updating;
        private bool dirty = true;
        private bool subscribed;
        private DateTime nextRefresh;

        public MainPage()
        {
            InitializeComponent();
            PackageName.Text = Package.Current.Id.FamilyName;
            timer.Tick += async (_, __) => await Publish();
            Loaded += async (_, __) =>
            {
                timer.Start();
                await Publish();
            };
            Unloaded += (_, __) =>
            {
                timer.Stop();
                if (subscribed) listener.NotificationChanged -= OnChange;
                subscribed = false;
            };
        }

        private async void OnChange(UserNotificationListener sender, UserNotificationChangedEventArgs args)
        {
            await Dispatcher.RunAsync(Windows.UI.Core.CoreDispatcherPriority.Normal, () =>
            {
                dirty = true;
                _ = Publish();
            });
        }

        private bool requesting;

        internal async Task RequestAccess()
        {
            if (requesting) return;
            requesting = true;
            try
            {
                var status = await listener.RequestAccessAsync();
                if (status == UserNotificationListenerAccessStatus.Denied)
                    await Windows.System.Launcher.LaunchUriAsync(new Uri("ms-settings:privacy-notifications"));
                dirty = true;
                await Publish();
            }
            catch (Exception error)
            {
                Status.Text = "Windows-Zugriff fehlgeschlagen: " + error.Message;
            }
            finally
            {
                requesting = false;
            }
        }

        private static string Clean(string text)
        {
            if (string.IsNullOrEmpty(text)) return "";
            text = text.Replace('\r', ' ').Replace('\n', ' ').Replace('\t', ' ').Replace('\0', ' ');
            if (text.Length <= 450) return text;
            int length = char.IsHighSurrogate(text[449]) ? 449 : 450;
            return text.Substring(0, length);
        }

        private async Task WriteSnapshot(string text)
        {
            var temp = await folder.CreateFileAsync("notifications.tmp", CreationCollisionOption.ReplaceExisting);
            await FileIO.WriteBytesAsync(temp, new UTF8Encoding(false).GetBytes(text));
            var index = await folder.CreateFileAsync("notifications.tsv", CreationCollisionOption.OpenIfExists);
            await temp.MoveAndReplaceAsync(index);
        }

        private async Task CacheIcon(UserNotification notification, string id)
        {
            string filename = id + ".icon";
            if (await folder.TryGetItemAsync(filename) != null) return;
            try
            {
                using (var logo = await notification.AppInfo.DisplayInfo.GetLogo(new Size(48, 48)).OpenReadAsync())
                {
                    if (logo.Size == 0 || logo.Size > MaxIconBytes) return;
                    using (var input = logo.AsStreamForRead())
                    {
                        var temp = await folder.CreateFileAsync(id + ".tmp", CreationCollisionOption.ReplaceExisting);
                        using (var output = await temp.OpenStreamForWriteAsync())
                        {
                            await input.CopyToAsync(output);
                        }
                        await temp.RenameAsync(filename, NameCollisionOption.ReplaceExisting);
                    }
                }
            }
            catch (Exception)
            {
                // App logos are optional and can disappear if the app is uninstalled.
            }
        }

        private async Task RemoveRequested(IEnumerable<StorageFile> files)
        {
            foreach (var file in files)
            {
                if (!file.Name.EndsWith(".dismiss", StringComparison.Ordinal)) continue;
                if (uint.TryParse(Path.GetFileNameWithoutExtension(file.Name),
                                  NumberStyles.None, CultureInfo.InvariantCulture, out uint id))
                {
                    listener.RemoveNotification(id);
                    await file.DeleteAsync();
                }
            }
        }

        private async Task Publish()
        {
            if (updating) return;
            updating = true;
            try
            {
                if (await folder.TryGetItemAsync("island-bridge-v1") == null)
                    await folder.CreateFileAsync("island-bridge-v1", CreationCollisionOption.OpenIfExists);
                var files = await folder.GetFilesAsync();
                bool commands = files.Any(file => file.Name.EndsWith(".dismiss", StringComparison.Ordinal));
                if (!dirty && !commands && DateTime.UtcNow < nextRefresh) return;
                dirty = false;
                nextRefresh = DateTime.UtcNow.AddSeconds(5);
                if (listener.GetAccessStatus() != UserNotificationListenerAccessStatus.Allowed)
                {
                    await WriteSnapshot("access-denied\n");
                    foreach (var file in files)
                        if (file.Name.EndsWith(".icon", StringComparison.Ordinal) ||
                            file.Name.EndsWith(".dismiss", StringComparison.Ordinal))
                            await file.DeleteAsync();
                    Status.Text = "Der Windows-Zugriff ist deaktiviert.";
                    return;
                }

                if (!subscribed)
                {
                    try
                    {
                        listener.NotificationChanged += OnChange;
                        subscribed = true;
                    }
                    catch (Exception)
                    {
                        // The periodic refresh remains available if events are unavailable.
                    }
                }
                await RemoveRequested(files);
                var notices = await listener.GetNotificationsAsync(NotificationKinds.Toast);
                var rows = new StringBuilder("island-v1\n");
                var keep = new HashSet<string>();
                foreach (var notification in notices.OrderByDescending(item => item.CreationTime).Take(MaxNotifications))
                {
                    var binding = notification.Notification.Visual.GetBinding(KnownNotificationBindings.ToastGeneric);
                    if (binding == null) continue;
                    var text = binding.GetTextElements().Select(element => element.Text).ToArray();
                    string id = notification.Id.ToString(CultureInfo.InvariantCulture);
                    rows.Append(string.Join("\t", new[] {
                        id, Clean(notification.AppInfo.DisplayInfo.DisplayName),
                        Clean(notification.AppInfo.AppUserModelId), Clean(text.FirstOrDefault()),
                        Clean(string.Join(" ", text.Skip(1)))
                    })).Append('\n');
                    await CacheIcon(notification, id);
                    keep.Add(id + ".icon");
                }
                await WriteSnapshot(rows.ToString());
                foreach (var file in files)
                    if (file.Name.EndsWith(".icon", StringComparison.Ordinal) && !keep.Contains(file.Name))
                        await file.DeleteAsync();
                Status.Text = $"Windows-Zugriff aktiv. Übertragene Hinweise: {keep.Count}.";
            }
            catch (Exception error)
            {
                Status.Text = "Bridge wartet auf den nächsten Versuch: " + error.Message;
            }
            finally
            {
                updating = false;
            }
        }
    }
}
