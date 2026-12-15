- **Custom map scripts can read trigger mouse coordinates outside mouse events.**
  The coordinates return zero and the mouse position returns null, so scripts that
  poll these getters can keep running.
