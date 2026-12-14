- **Editor tests no longer fail after a pull that added editor texts.** Running the tests now installs the shipped
  files first, so they never read an older build's copy of the editor's own strings.
