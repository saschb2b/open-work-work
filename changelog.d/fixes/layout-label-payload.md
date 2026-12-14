- **A text frame sent without its label no longer reads past the end of the interface data.** The client copies a
  text's label out of the server's layout and draws a missing one plainly, instead of taking stray bytes for its offset,
  font and flags.
