- **An oversize local packet is dropped instead of overrunning memory.** A packet between the local server and client
  that is larger than the receiver's buffer is now logged and skipped; it used to be copied past the buffer's end.
