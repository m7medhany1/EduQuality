#!/usr/bin/env bash
set -e
sudo apt-get update
sudo apt-get install -y libdrogon-dev libjsoncpp-dev uuid-dev zlib1g-dev libssl-dev libpq-dev postgresql
sudo service postgresql start
sudo -u postgres psql -c "CREATE USER eduquality WITH PASSWORD 'eduquality' SUPERUSER;" || true
sudo -u postgres psql -c "CREATE DATABASE eduquality OWNER eduquality;" || true
for f in db/migrations/*.sql; do PGPASSWORD=eduquality psql -h localhost -U eduquality -d eduquality -f "$f" || true; done
cmake -B build && cmake --build build -j
echo "Done. Run: ./build/eduquality   (service postgresql start after restart)"
