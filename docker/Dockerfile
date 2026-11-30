FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive \
    TZ=Etc/UTC \
    LANG=C.UTF-8

RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates \
        curl \
        gnupg \
        software-properties-common \
        build-essential \
        cmake \
        ninja-build \
        make \
        gcc \
        g++ \
        pkg-config \
        git \
        libzmq3-dev \
        libyaml-cpp-dev \
        libsctp-dev \
        libgtest-dev \
        libfftw3-dev \
        libmbedtls-dev \
        iproute2 \
        psmisc \
        iputils-ping \
        iperf3 \
        python3 \
        python3-pip \
        python3-yaml \
        python3-zmq \
        python3-numpy \
        libboost-program-options-dev \
        libconfig++-dev \
        libpcsclite-dev \
        pcscd \
        pcsc-tools \
        sudo \
    && rm -rf /var/lib/apt/lists/*

# Open5GS official PPA
RUN add-apt-repository -y ppa:open5gs/latest \
    && apt-get update \
    && apt-get install -y --no-install-recommends \
        open5gs \
    && rm -rf /var/lib/apt/lists/*

# MongoDB Community repository (Ubuntu 24.04 / noble)
RUN install -d -m 0755 /etc/apt/keyrings \
    && curl -fsSL https://www.mongodb.org/static/pgp/server-8.0.asc \
        | gpg -o /etc/apt/keyrings/mongodb-server-8.0.gpg --dearmor \
    && echo "deb [ arch=amd64,arm64 signed-by=/etc/apt/keyrings/mongodb-server-8.0.gpg ] https://repo.mongodb.org/apt/ubuntu noble/mongodb-org/8.0 multiverse" \
        > /etc/apt/sources.list.d/mongodb-org-8.0.list \
    && apt-get update \
    && apt-get install -y --no-install-recommends mongodb-org \
    && rm -rf /var/lib/apt/lists/*

# Create persistent MongoDB directories under the bind-mounted workspace.
RUN mkdir -p /workspace/mongodb/data /workspace/mongodb/logs

COPY docker/start-services.sh /usr/local/bin/start-services.sh
RUN chmod +x /usr/local/bin/start-services.sh

EXPOSE 27017 38412 36412 2152

USER root

# Starts MongoDB, waits for it, then starts AMF, SMF, and UPF.
CMD ["/usr/local/bin/start-services.sh"]