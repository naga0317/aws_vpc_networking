pipeline {
    agent { label 'ubuntu-cpp-netns' }

    options {
        timestamps()
        disableConcurrentBuilds()
        timeout(time: 30, unit: 'MINUTES')
        buildDiscarder(logRotator(numToKeepStr: '20'))
    }

    environment {
        BUILD_DIR = 'build'
        PACKAGE_DIR = 'dist'
        APP_NAME = 'mini-vpc'
    }

    stages {
        stage('Checkout') {
            steps {
                checkout scm
                sh 'git status --short'
            }
        }

        stage('Install / Verify Dependencies') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    for tool in cmake c++ ip ping tar sha256sum pkg-config; do
                        command -v "$tool" >/dev/null || { echo "Missing required tool: $tool"; exit 1; }
                    done
                    cmake --version
                    c++ --version | head -n 1
                    ip -Version
                    pkg-config --modversion sqlite3
                '''
            }
        }

        stage('Configure and Build') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    cmake -S . -B "$BUILD_DIR" \\
                        -DCMAKE_BUILD_TYPE=Release \\
                        -DBUILD_TESTING=ON \\
                        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
                    cmake --build "$BUILD_DIR" --parallel "$(nproc)"
                '''
            }
        }

        stage('Unit Tests') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    ctest --test-dir "$BUILD_DIR" --output-on-failure
                '''
            }
        }

        stage('Static Analysis') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    if command -v cppcheck >/dev/null 2>&1; then
                        cppcheck --enable=warning,performance,portability \\
                            --error-exitcode=1 --inline-suppr \\
                            --std=c++20 --language=c++ \\
                            -I include src tests
                    else
                        echo 'cppcheck is not installed; static-analysis check skipped.'
                    fi
                '''
            }
        }

        stage('ASan and UBSan Build') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    cmake -S . -B build-sanitized \\
                        -DCMAKE_BUILD_TYPE=Debug \\
                        -DBUILD_TESTING=ON \\
                        -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \\
                        -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
                    cmake --build build-sanitized --parallel "$(nproc)"
                    ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \\
                    UBSAN_OPTIONS=halt_on_error=1 \\
                        ctest --test-dir build-sanitized --output-on-failure
                '''
            }
        }

        stage('Linux Network Integration Test') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    ./ci/run-network-integration.sh "$WORKSPACE/$BUILD_DIR/mini-vpc"
                '''
            }
        }

        stage('Package') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    VERSION="$(git describe --tags --always 2>/dev/null || git rev-parse --short HEAD)"
                    ./ci/package.sh "$BUILD_DIR/mini-vpc" "$VERSION" "${BUILD_NUMBER:-local}"
                '''
                archiveArtifacts artifacts: 'dist/*', fingerprint: true
            }
        }

        stage('Deploy to Ubuntu Staging') {
            when {
                allOf {
                    branch 'main'
                    expression { return env.DEPLOY_HOST?.trim() }
                }
            }
            steps {
                sshagent(credentials: ['minivpc-deploy-key']) {
                    sh '''#!/usr/bin/env bash
                        set -euo pipefail
                        PACKAGE="$(find dist -maxdepth 1 -name 'mini-vpc-*.tar.gz' -print -quit)"
                        test -n "$PACKAGE"
                        REMOTE_TMP="/tmp/$(basename "$PACKAGE")"
                        scp -o BatchMode=yes -o StrictHostKeyChecking=yes \\
                            "$PACKAGE" "${DEPLOY_USER}@${DEPLOY_HOST}:${REMOTE_TMP}"
                        ssh -o BatchMode=yes -o StrictHostKeyChecking=yes \\
                            "${DEPLOY_USER}@${DEPLOY_HOST}" \\
                            "sudo /usr/local/sbin/deploy-mini-vpc '${REMOTE_TMP}'"
                    '''
                }
            }
        }
    }

    post {
        always {
            sh '''#!/usr/bin/env bash
                set +e
                if command -v sudo >/dev/null 2>&1 && [[ -x "$WORKSPACE/$BUILD_DIR/mini-vpc" ]]; then
                    sudo -n "$WORKSPACE/$BUILD_DIR/mini-vpc" lab cleanup >/dev/null 2>&1 || true
                fi
                rm -rf build-sanitized
            '''
            archiveArtifacts artifacts: 'build/Testing/Temporary/LastTest.log', allowEmptyArchive: true
        }
        success {
            echo 'MiniVPC CI pipeline completed successfully.'
        }
        failure {
            echo 'MiniVPC pipeline failed. Review the stage logs and archived test output.'
        }
    }
}
