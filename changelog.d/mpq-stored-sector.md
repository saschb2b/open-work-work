- **A file in an archive is read whole when one of its uncompressed sectors looks compressed.** A map packed inside
  an archive could come back a few kilobytes short and fail to load.
