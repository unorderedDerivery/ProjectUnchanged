// Runs on every push to main. Needs a Windows agent in a logged-in desktop session:
// the smoke test opens the game window. Setup: Tools/ci/README.md

pipeline {
    agent any

    options {
        timestamps()
        timeout(time: 3, unit: 'HOURS')
        disableConcurrentBuilds()
    }

    parameters {
        // The smoke test's clear run walks only the floors touched since the last build that passed
        // (Tools/ci/Select-Floors.ps1). Tick this in "Build with Parameters" to walk all of them.
        booleanParam(name: 'ALL_FLOORS', defaultValue: false, description: 'Smoke test: walk every floor, whatever changed')
    }

    environment {
        GAME_VERSION = "1.0.0-b${env.BUILD_NUMBER}"
    }

    stages {
        stage('Clean') {
            steps {
                bat 'if exist Build rmdir /s /q Build'
            }
        }

        stage('Test') {
            steps {
                bat 'powershell -NoProfile -ExecutionPolicy Bypass -File Tools\\Run-Tests.ps1'
            }
        }

        stage('Package and smoke test') {
            steps {
                // GIT_PREVIOUS_SUCCESSFUL_COMMIT, set by the checkout, tells the script where the last passing build was
                bat "powershell -NoProfile -ExecutionPolicy Bypass -File Tools\\Build-Package.ps1 -Version %GAME_VERSION% -SmokeTest${params.ALL_FLOORS ? ' -AllFloors' : ''}"
            }
        }
    }

    post {
        success {
            archiveArtifacts artifacts: 'Build/*.zip, Build/*.sha256.txt', fingerprint: true
        }
        always {
            archiveArtifacts artifacts: 'Saved/Logs/ci-tests.log', allowEmptyArchive: true
        }
    }
}
