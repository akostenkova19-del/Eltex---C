#!/usr/bin/env bash
set -e
make

logs=$(mktemp -d)

./pubsub -b &
broker_pid=$!
sleep 1
kill -0 "$broker_pid" 2>/dev/null || exit 1

./pubsub -s спорт музыка > "$logs/sub1" &
sub1_pid=$!
./pubsub -s музыка > "$logs/sub2" &
sub2_pid=$!
sleep 2

./pubsub -p спорт &
pub1_pid=$!
./pubsub -p музыка &
pub2_pid=$!
sleep 7

printf '\nОтправляю SIGINT брокеру.\n'
status=0
kill -INT "$broker_pid" || status=1
wait "$broker_pid" || status=1

for pid in "$sub1_pid" "$sub2_pid" "$pub1_pid" "$pub2_pid"; do
    wait "$pid" || status=1
done

printf '\n Подписчик 1 (спорт и музыка)\n'
cat "$logs/sub1"
printf '\n Подписчик 2 (только музыка)\n'
cat "$logs/sub2"
exit "$status"