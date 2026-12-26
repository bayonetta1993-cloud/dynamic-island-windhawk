using Windows.ApplicationModel.Activation;
using Windows.UI.Xaml;

namespace IslandNotificationBridge
{
    sealed partial class App : Application
    {
        public App()
        {
            InitializeComponent();
        }

        protected override async void OnLaunched(LaunchActivatedEventArgs args)
        {
            if (Window.Current.Content == null) Window.Current.Content = new MainPage();
            Window.Current.Activate();
            if (args.Arguments == "access")
                await ((MainPage)Window.Current.Content).RequestAccess();
        }
    }
}
