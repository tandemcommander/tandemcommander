# Data model - 443-portable-regsites-plugins

No stored data. One concept:

- **Registry site**: (file relative to the root, line number, line text). A site is a code line
  (after stripping `//` and `/* */` comments and string / character literals) that contains the
  whole word `HKEY_CURRENT_USER` or `RegOpenCurrentUser`. It is *classified* when the original
  line contains `portable:`. The check counts all sites and lists the unclassified ones.
