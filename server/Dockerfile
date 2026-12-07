FROM ubuntu:22.04
RUN apt-get update && apt-get install -y --no-install-recommends python3 ca-certificates libcurl4 libssl3 && rm -rf /var/lib/apt/lists/*
RUN useradd --create-home --uid 10001 bxmine
WORKDIR /app
COPY --chown=10001:10001 server /app/server
COPY --chown=10001:10001 dist /app/dist
USER 10001
EXPOSE 8080/tcp 19132/udp
ENV BX_BIND=0.0.0.0 BX_DATA_DIR=/app/server/data BX_BEDROCK_DIR=/app/server/bedrock BX_BACKUPS_DIR=/app/server/backups
CMD ["python3", "server/app.py"]
