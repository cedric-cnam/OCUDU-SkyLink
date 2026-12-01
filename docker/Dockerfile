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
        iptables \
        lksctp-tools \
        net-tools \
        procps \
        psmisc \
        iputils-ping \
        iperf3 \
        tcpdump \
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

# Patch Open5GS AMF/UPF configs to support both Loopback (127.0.0.5) and
# IP Network Namespace + ISL scenarios (10.53.0.10 / 10.53.0.11) on PLMN 999/70.
RUN python3 -c '\
import yaml; \
amf_p = "/etc/open5gs/amf.yaml"; \
amf = yaml.safe_load(open(amf_p)); \
ngap = amf.setdefault("amf", {}).setdefault("ngap", {}); \
ngap["server"] = [{"address": "127.0.0.5"}, {"address": "10.53.0.10"}]; \
amf["amf"]["guami"] = [{"plmn_id": {"mcc": 999, "mnc": 70}, "amf_id": {"region": 2, "set": 1}}]; \
amf["amf"]["tai"] = [{"plmn_id": {"mcc": 999, "mnc": 70}, "tac": 1}]; \
amf["amf"]["plmn_support"] = [{"plmn_id": {"mcc": 999, "mnc": 70}, "s_nssai": [{"sst": 1}]}]; \
yaml.safe_dump(amf, open(amf_p, "w"), sort_keys=False); \
upf_p = "/etc/open5gs/upf.yaml"; \
upf = yaml.safe_load(open(upf_p)); \
upf.setdefault("upf", {}).setdefault("gtpu", {})["server"] = [{"address": "10.53.0.11"}]; \
yaml.safe_dump(upf, open(upf_p, "w"), sort_keys=False)'

# Create runtime/log directories and persistent MongoDB mount target.
RUN mkdir -p /var/log/open5gs /workspace/mongodb/data /workspace/mongodb/logs

WORKDIR /workspace

ENV LD_LIBRARY_PATH=/workspace/project/srsRAN_4G/build/lib/src/phy/rf

COPY docker/start-services.sh /usr/local/bin/start-services.sh
RUN chmod +x /usr/local/bin/start-services.sh

EXPOSE 27017 38412 36412 2152

USER root

# Initializes loopback/ogstun networking, starts MongoDB + full Open5GS 5G SA core, and seeds test subscribers.
CMD ["/usr/local/bin/start-services.sh"]
