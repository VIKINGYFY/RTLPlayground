# DHCP snooping

DHCP snooping stops a DHCP server that is plugged into the wrong port from
handing out addresses. The switch hardware drops DHCP server replies on untrusted ports.

Open **DHCP Services → DHCP Snooping** to enable snooping and select trusted ports.

```
dhcp snooping trust <port>...
dhcp snooping trust none
dhcp snooping on
dhcp snooping off
dhcp snooping
dhcp snooping binding
```

`dhcp snooping trust` sets the list of trusted ports, normally the uplink
towards the real DHCP server. Without any argument after `dhcp snooping`, the
command prints the current state. For example, with the DHCP server behind
port 9:

```
dhcp snooping trust 9
dhcp snooping on
```

As long as no port is trusted, `dhcp snooping on` does not filter anything and
says so: every port would be untrusted, including the one the real server is
on. Both commands are kept in the saved configuration, and the order in which
they are replayed at boot does not matter.

UDP packets from port 67 to ports 68 (clients) and 67 (relays) are dropped
on untrusted ports. A DHCP relay agent also sends from port 67 and has
to sit on a trusted port. The switch's own DHCP client (`ip dhcp`) is behind
the same filter: the port towards its DHCP server must be trusted, or the
lease will not be renewed. DHCPv6 is not covered.

## Bindings

While snooping is on, the switch also keeps a table of the addresses the DHCP
server handed out, `dhcp snooping binding` lists it:

```
02:00:00:00:00:c1 10.99.0.50 vlan 2 port 4 lease 118 s
```

A request from a client on an untrusted port creates an entry with the
client's MAC address, VLAN and port, shown as `pending`. An ACK from a trusted
port fills in the address and the lease time, and the entry is removed when the
lease runs out, on a NAK, a RELEASE or a DECLINE, or when a pending entry sees
no ACK within 60 seconds. The remaining lease is shown in seconds, minutes,
hours or days, and as `infinite` when the ACK carries no lease time. The table
holds 32 entries. A request from a further client is not recorded until an
entry is free. It is not saved, and turning snooping off clears it. It is the groundwork for IP source guard and dynamic
ARP inspection, which do not exist yet.

A client message counts only if its source MAC address matches the client
hardware address inside it. A RELEASE or DECLINE removes an entry only when it
arrives on the port the entry was learned on, and a REQUEST from another port
is ignored; a DISCOVER from another port moves the entry there and sets it back
to pending. An ACK without an address, the reply to a DHCPINFORM, leaves the
entry as it is.

The built-in copy rules apply on ports with an ACL default permit policy.
With `acl default drop`, DHCP requires an explicit permit rule to pass.
That permit can take precedence over the built-in copy, so binding
collection on that port depends on the user rules.

## Hardware notes

Snooping uses four rules of the ACL rule table, numbers 65 to 68, just past
the 64 rules the `acl` command uses (see acl.md). A user rule that matches the
same frames and has a forwarding action therefore takes precedence. The
rules match IPv4 UDP frames by source and destination port.

| rule | ingress | UDP ports | action |
|---|---|---|---|
| 65 | untrusted | 67 → 68 | drop |
| 66 | trusted, default permit | 67 → 68 | copy to the CPU |
| 67 | untrusted, default permit | 68 → 67 | copy to the CPU |
| 68 | untrusted | 67 → 67 | drop |

A copy leaves the normal forwarding of the frame alone. It is needed because a
server usually answers a client with a unicast frame the CPU would not see.
Replies to a relay on a trusted port follow normal forwarding. Copies of frames addressed to
another MAC address do not reach the switch's own IP stack; broadcast DHCP
replies do, and its DHCP client ignores those with a transaction ID that is not
its own.
