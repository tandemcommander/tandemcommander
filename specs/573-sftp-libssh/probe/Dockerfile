# The server of the probes of feature 573: OpenSSH 10 (Debian 13), which prefers mlkem768x25519-sha256.
#   docker build -t tandem-sftp-test-10 specs/573-sftp-libssh/probe
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends openssh-server && rm -rf /var/lib/apt/lists/* \
 && mkdir -p /run/sshd && ssh-keygen -A \
 && useradd -m -s /bin/bash tctest && echo 'tctest:tandem123' | chpasswd
EXPOSE 22
CMD ["/usr/sbin/sshd", "-D", "-e"]
