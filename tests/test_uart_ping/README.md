PORT="/dev/ttyACM1"
stty -F "$PORT" 115200 cs8 -cstopb -parenb raw -echo
cat "$PORT"

