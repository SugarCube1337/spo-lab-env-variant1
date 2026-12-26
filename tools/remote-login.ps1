# PasswordBox keeps the service password out of the terminal.
$ErrorActionPreference = 'Stop'
$folder = Join-Path $env:LOCALAPPDATA 'SPO-Lab3'
$file = Join-Path $folder 'RemoteTasks.xml'
Add-Type -AssemblyName PresentationFramework
$form = [Windows.Markup.XamlReader]::Parse(@'
<Window xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
  Title="SPO Lab 3 | RemoteTasks" Width="440" SizeToContent="Height"
  ResizeMode="NoResize" WindowStartupLocation="CenterScreen" Topmost="True">
  <StackPanel Margin="24">
    <TextBlock FontSize="20" Text="RemoteTasks"/>
    <TextBlock Margin="0,10,0,14" TextWrapping="Wrap" Text="Save your personal RemoteTasks credentials encrypted for this Windows user (DPAPI)."/>
    <TextBlock Text="Service login"/>
    <TextBox Name="Login" Padding="5" Margin="0,4,0,12"/>
    <TextBlock Text="Password"/>
    <PasswordBox Name="Secret" Padding="5" Margin="0,4,0,18"/>
    <StackPanel Orientation="Horizontal" HorizontalAlignment="Right">
      <Button IsCancel="True" Padding="15,5" Margin="0,0,10,0">Cancel</Button>
      <Button Name="Save" IsDefault="True" Padding="15,5">Save locally</Button>
    </StackPanel>
  </StackPanel>
</Window>
'@)
$login = $form.FindName('Login')
$secret = $form.FindName('Secret')
$form.FindName('Save').Add_Click({
    if ($login.Text.Trim() -and $secret.SecurePassword.Length) { $form.DialogResult = $true }
})
$null = $login.Focus()
if (!$form.ShowDialog()) { return }
$null = New-Item -ItemType Directory -Force -Path $folder
@{
    Login = ConvertTo-SecureString -AsPlainText -Force -String $login.Text.Trim()
    Password = $secret.SecurePassword
} | Export-Clixml -LiteralPath $file
Write-Host 'RemoteTasks profile saved for this Windows user.'
