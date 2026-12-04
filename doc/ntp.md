# Time

The switch has no battery backed clock. It counts seconds from power on, and
it can take the date and time from an NTP server once the network is up. The
time is lost at every restart and set again at the first synchronisation.

```
ntp server <name|ip>     # default ntp.aliyun.com
ntp interval <1-1440>    # minutes between two synchronisations, default 60
ntp timezone <+hh:mm>    # offset from UTC, default +08:00
ntp dst off|eu|us        # daylight saving rule
ntp on
ntp off
ntp                      # settings and time
time                     # local date and time
```

The client is enabled by default. It synchronises at startup once the
management address is available, then after every interval. It speaks
SNTP version 4. A server given by name is resolved through the DNS
resolver before every synchronisation. An answer from an unsynchronised
server is ignored, and a failed attempt is repeated after 30 seconds.

The local time is UTC plus the time zone offset, plus one hour while daylight
saving time applies:

* `eu`: from 01:00 UTC on the last Sunday of March to 01:00 UTC on the last
  Sunday of October;
* `us`: from 02:00 local time on the second Sunday of March to 02:00 local
  time on the first Sunday of November.

The dashboard and the Time card of the System page display the device's
local time with its UTC offset. The Time card also shows the settings and
last synchronisation. Settings made there or on the console take effect
immediately and are kept across restarts once saved.
