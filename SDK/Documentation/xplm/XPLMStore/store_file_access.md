<h1>Store File Access</h1>

---

<div class="sym-block sym-function" data-name="XPLMIsStoreManagedPlugin" data-type="function" markdown="1">

<div class="sym-title-row" markdown="1">

## XPLMIsStoreManagedPlugin { .symbol-title }

<span class="sym-badge badge-fn">function</span> <span class="sym-badge badge-version">XPLM460</span>

</div>

Returns non-zero if the calling plugin is a store-managed plugin.

<div class="xplm-code" markdown="1">

```cpp
XPLM_API int XPLMIsStoreManagedPlugin(void);
```

</div>

</div>

---

<div class="sym-block sym-enum" data-name="XPLMDecryptResult" data-type="enum" markdown="1">

<div class="sym-title-row" markdown="1">

## XPLMDecryptResult { .symbol-title }

<span class="sym-badge badge-enum">enum</span> <span class="sym-badge badge-version">XPLM460</span>

</div>

These enums define the result of a decryption operation.

<div class="enum-table" markdown="1">

| Name | Value | Description |
|:--|:--|:--|
| xplmDecrypt_Ok | 1 | Decryption succeeded |
| xplmDecrypt_NotAllowed | -1 | Decryption failed, the calling plugin is not allowed to decrypt requested file |
| xplmDecrypt_FileError | -2 | Decryption failed due to a file error. |

</div>

</div>

---

<div class="sym-block sym-callback" data-name="XPLMStoreFileReceiver_f" data-type="callback" markdown="1">

<div class="sym-title-row" markdown="1">

## XPLMStoreFileReceiver_f { .symbol-title }

<span class="sym-badge badge-cb">callback</span> <span class="sym-badge badge-version">XPLM460</span>

</div>

Receives the contents of a file read by XPLMStoreDecryptFile() or XPLMStoreLoadFile().
X-Plane calls it one time, before that function returns, also for an empty file
(inSize is 0, inData can be NULL). inData is valid only during the call: copy the
data you need. X-Plane erases decrypted data after the call.

<div class="xplm-code" markdown="1">

```cpp
typedef void (* XPLMStoreFileReceiver_f)(
                         const void *         inData,
                         int                  inSize,
                         void*                inRefcon
                    );
```

</div>

</div>

---

<div class="sym-block sym-function" data-name="XPLMStoreDecryptFile" data-type="function" markdown="1">

<div class="sym-title-row" markdown="1">

## XPLMStoreDecryptFile { .symbol-title }

<span class="sym-badge badge-fn">function</span> <span class="sym-badge badge-version">XPLM460</span>

</div>

Decrypts a store-managed file that belongs to the calling plugin and is located
under the plugin's own folder (its plugins/<name>/ subtree). A file outside
that folder is not accessible, even if it belongs to the same product.
Path must be relative to the X-System folder.
Returns xplmDecrypt_Ok on success, another XPLMDecryptResult value on failure.
On success X-Plane calls inReceiver with the decrypted contents before
this function returns. On failure inReceiver is not called.

<div class="xplm-code" markdown="1">

```cpp
XPLM_API int XPLMStoreDecryptFile(
                         const char *         inFilePath,
                         XPLMStoreFileReceiver_f inReceiver,
                         void*                inRefcon
                    );
```

</div>


**See associated types:**

- [XPLMStoreFileReceiver_f](#xplmstorefilereceiver_f)
</div>

---

<div class="sym-block sym-function" data-name="XPLMStoreLoadFile" data-type="function" markdown="1">

<div class="sym-title-row" markdown="1">

## XPLMStoreLoadFile { .symbol-title }

<span class="sym-badge badge-fn">function</span> <span class="sym-badge badge-version">XPLM460</span>

</div>

Loads a store-managed file that belongs to the calling plugin and is located
under the plugin's own folder (its plugins/<name>/ subtree). A file outside
that folder is not accessible, even if it belongs to the same product.
Path must be relative to the X-System folder.
Returns 1 on success, 0 or a negative errno-style value on failure.
On success X-Plane calls inReceiver with the file contents before
this function returns. On failure inReceiver is not called.

<div class="xplm-code" markdown="1">

```cpp
XPLM_API int XPLMStoreLoadFile(
                         const char *         inFilePath,
                         XPLMStoreFileReceiver_f inReceiver,
                         void*                inRefcon
                    );
```

</div>


**See associated types:**

- [XPLMStoreFileReceiver_f](#xplmstorefilereceiver_f)
</div>

---

<div class="sym-block sym-function" data-name="XPLMStoreIsEncrypted" data-type="function" markdown="1">

<div class="sym-title-row" markdown="1">

## XPLMStoreIsEncrypted { .symbol-title }

<span class="sym-badge badge-fn">function</span> <span class="sym-badge badge-version">XPLM460</span>

</div>

Checks whether a store-managed file that belongs to the calling plugin and is
located under the plugin's own folder (its plugins/<name>/ subtree) is
encrypted. Path must be relative to the X-System folder.
Returns 1 if the file is encrypted, 0 if it is not encrypted, and -1 on error
(the calling plugin is not store-managed, the file is not a known store-managed
file, or it is not under the calling plugin's own folder).

<div class="xplm-code" markdown="1">

```cpp
XPLM_API int XPLMStoreIsEncrypted(
                         const char *         inFilePath
                    );
```

</div>

</div>

---



<!-- whitespace for navigation purposes -->
<div class="page-spacer"></div>