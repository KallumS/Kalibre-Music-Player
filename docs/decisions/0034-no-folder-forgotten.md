# 0034: No folder forgotten between scans

Accepted, 28 December 2026.

A new scan of the library stops the one going. The folders that one hadn't
finished were forgotten, so of two folders added one after the other, or one
added as another changed, the first could stay empty until the next scan.

Now what was left is looked through with the new ones. Files already read
aren't read again. A folder removed while it was being read stays removed: what
was read from it is dropped.

Found by a test that failed once on GitHub's Mac and passed the next time.
