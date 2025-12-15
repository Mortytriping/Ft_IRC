FROM debian:bookworm

RUN apt update
RUN apt install -y \
	weechat \
	netcat-openbsd

