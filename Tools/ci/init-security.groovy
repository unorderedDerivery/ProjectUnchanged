// Runs at every Jenkins start. Creates the admin account once, from admin-password.txt next to the Jenkins home.

import hudson.security.FullControlOnceLoggedInAuthorizationStrategy
import hudson.security.HudsonPrivateSecurityRealm
import jenkins.model.Jenkins
import jenkins.model.JenkinsLocationConfiguration

def jenkins = Jenkins.get()

if (!(jenkins.securityRealm instanceof HudsonPrivateSecurityRealm)) {
    def password = new File(jenkins.rootDir.parentFile, 'admin-password.txt').text.trim()
    def realm = new HudsonPrivateSecurityRealm(false)
    realm.createAccount('admin', password)
    jenkins.securityRealm = realm

    def strategy = new FullControlOnceLoggedInAuthorizationStrategy()
    strategy.allowAnonymousRead = false
    jenkins.authorizationStrategy = strategy
}

// the machine compiles and cooks one build at a time
jenkins.numExecutors = 1
jenkins.save()

def location = JenkinsLocationConfiguration.get()
location.url = 'http://127.0.0.1:8080/'
location.save()
