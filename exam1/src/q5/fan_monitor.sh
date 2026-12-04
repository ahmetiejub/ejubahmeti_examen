#!/bin/sh
# External application: reads the temperature driver and decides on the fan.
THRESHOLD=30000   # 30 degC in millidegrees
while true; do
	T=$(cat /dev/lps25h_temp)
	if [ "$T" -gt "$THRESHOLD" ]; then
		echo "T=$T mdegC : FAN ON"
	else
		echo "T=$T mdegC : FAN OFF"
	fi
	sleep 1
done
