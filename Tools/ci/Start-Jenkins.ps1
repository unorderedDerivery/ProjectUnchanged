# Starts Jenkins in the logged-in session, because the smoke test opens the game window. A Windows service could not.
# Listens on this PC only.

param(
    [string]$JenkinsDir = (Join-Path $env:USERPROFILE "Jenkins")
)

$Java = Get-ChildItem (Join-Path $JenkinsDir "jdk-*\bin\java.exe") | Select-Object -First 1
$env:JENKINS_HOME = Join-Path $JenkinsDir "home"

Start-Process $Java.FullName -WindowStyle Hidden `
    -RedirectStandardOutput (Join-Path $JenkinsDir "jenkins.out.log") `
    -RedirectStandardError (Join-Path $JenkinsDir "jenkins.log") `
    -ArgumentList "-Xmx1g", "-Djenkins.install.runSetupWizard=false", `
        "-jar", "`"$(Join-Path $JenkinsDir 'jenkins.war')`"", "--httpListenAddress=127.0.0.1", "--httpPort=8080"
