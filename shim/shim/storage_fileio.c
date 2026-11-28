/* uwpshim - Windows.Storage.FileIO statics (IFileIOStatics) over Win32 file I/O.
 *
 * Text is read with BOM detection (UTF-8 / UTF-16LE / UTF-16BE, default UTF-8)
 * and written the way Windows does it: UTF-8 with a BOM for WriteText /
 * WriteLines (UTF-16 with a BOM for the WithEncoding overloads); Append*
 * writes the BOM only when the file is empty or new. */

#include "storage_private.h"

static const WCHAR async_hstring_name[] = L"Windows.Foundation.IAsyncOperation`1<String>";
static const WCHAR async_lines_name[] = L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVector`1<String>>";
static const WCHAR async_buffer_name[] = L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IBuffer>";

/* ------------------------------------------------------------------------
 * Text encoding helpers
 * ------------------------------------------------------------------------ */
/* Decodes `size` bytes; a BOM wins over the requested encoding. Result is malloc'd (NUL-terminated). */
static HRESULT decode_text(const BYTE *data, UINT32 size, UnicodeEncoding encoding, WCHAR **text, UINT32 *length)
{
    WCHAR *wide;
    UINT32 i, count;
    int len;

    *text = NULL;
    *length = 0;
    if (size >= 3 && data[0] == 0xef && data[1] == 0xbb && data[2] == 0xbf)
    {
        encoding = UnicodeEncoding_Utf8;
        data += 3;
        size -= 3;
    }
    else if (size >= 2 && data[0] == 0xff && data[1] == 0xfe)
    {
        encoding = UnicodeEncoding_Utf16LE;
        data += 2;
        size -= 2;
    }
    else if (size >= 2 && data[0] == 0xfe && data[1] == 0xff)
    {
        encoding = UnicodeEncoding_Utf16BE;
        data += 2;
        size -= 2;
    }

    if (encoding == UnicodeEncoding_Utf8)
    {
        len = size ? MultiByteToWideChar(CP_UTF8, 0, (const char *)data, size, NULL, 0) : 0;
        if (size && !len) return hr_from_last_error();
        if (!(wide = malloc((len + 1) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
        if (len) MultiByteToWideChar(CP_UTF8, 0, (const char *)data, size, wide, len);
        wide[len] = 0;
        *text = wide;
        *length = len;
        return S_OK;
    }

    count = size / 2;
    if (!(wide = malloc((count + 1) * sizeof(WCHAR)))) return E_OUTOFMEMORY;
    for (i = 0; i < count; i++)
        wide[i] = encoding == UnicodeEncoding_Utf16BE ? (WCHAR)((data[2 * i] << 8) | data[2 * i + 1])
                                                      : (WCHAR)(data[2 * i] | (data[2 * i + 1] << 8));
    wide[count] = 0;
    *text = wide;
    *length = count;
    return S_OK;
}

/* Encodes text (optionally with a BOM) into a malloc'd byte array. */
static HRESULT encode_text(const WCHAR *text, UINT32 length, UnicodeEncoding encoding, BOOL bom, BYTE **data, UINT32 *size)
{
    BYTE *bytes;
    UINT32 i, offset = 0;
    int len;

    *data = NULL;
    *size = 0;
    if (encoding == UnicodeEncoding_Utf8)
    {
        len = length ? WideCharToMultiByte(CP_UTF8, 0, text, length, NULL, 0, NULL, NULL) : 0;
        if (length && !len) return hr_from_last_error();
        if (!(bytes = malloc(len + 3 + 1))) return E_OUTOFMEMORY;
        if (bom)
        {
            bytes[0] = 0xef;
            bytes[1] = 0xbb;
            bytes[2] = 0xbf;
            offset = 3;
        }
        if (len) WideCharToMultiByte(CP_UTF8, 0, text, length, (char *)bytes + offset, len, NULL, NULL);
        *data = bytes;
        *size = offset + len;
        return S_OK;
    }
    if (encoding != UnicodeEncoding_Utf16LE && encoding != UnicodeEncoding_Utf16BE) return E_INVALIDARG;
    if (!(bytes = malloc((length + 1) * 2 + 1))) return E_OUTOFMEMORY;
    if (bom)
    {
        bytes[0] = encoding == UnicodeEncoding_Utf16BE ? 0xfe : 0xff;
        bytes[1] = encoding == UnicodeEncoding_Utf16BE ? 0xff : 0xfe;
        offset = 2;
    }
    for (i = 0; i < length; i++)
    {
        if (encoding == UnicodeEncoding_Utf16BE)
        {
            bytes[offset + 2 * i] = text[i] >> 8;
            bytes[offset + 2 * i + 1] = text[i] & 0xff;
        }
        else
        {
            bytes[offset + 2 * i] = text[i] & 0xff;
            bytes[offset + 2 * i + 1] = text[i] >> 8;
        }
    }
    *data = bytes;
    *size = offset + length * 2;
    return S_OK;
}

static BOOL file_is_empty_or_missing(const WCHAR *path)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &data)) return TRUE;
    return !data.nFileSizeHigh && !data.nFileSizeLow;
}

/* Writes or appends encoded text to the file. */
static HRESULT write_text(IStorageFile *file, const WCHAR *text, UINT32 length, UnicodeEncoding encoding, BOOL append)
{
    WCHAR *path;
    BYTE *data;
    UINT32 size;
    HRESULT hr;

    if (FAILED(hr = storage_item_path((IUnknown *)file, &path))) return hr;
    hr = encode_text(text, length, encoding, !append || file_is_empty_or_missing(path), &data, &size);
    if (SUCCEEDED(hr))
    {
        hr = storage_write_file(path, data, size, append);
        if (FAILED(hr)) WARN("writing %u bytes to %ls failed, hr %#lx\n", size, path, (unsigned long)hr);
        else TRACE("%s %u bytes to %ls\n", append ? "appended" : "wrote", size, path);
    }
    free(data);
    free(path);
    return hr;
}

/* Joins an IIterable<HSTRING> into "line\r\n" text (malloc'd). */
static HRESULT join_lines(IIterable_HSTRING *lines, WCHAR **text, UINT32 *length)
{
    IIterator_HSTRING *iterator;
    boolean has_current = FALSE;
    WCHAR *buffer = NULL;
    UINT32 len = 0, capacity = 0;
    HRESULT hr;

    *text = NULL;
    *length = 0;
    if (!lines) return E_INVALIDARG;
    if (FAILED(hr = IIterable_HSTRING_First(lines, &iterator))) return hr;
    hr = IIterator_HSTRING_get_HasCurrent(iterator, &has_current);
    while (SUCCEEDED(hr) && has_current)
    {
        HSTRING line = NULL;
        const WCHAR *line_text;
        UINT32 line_len = 0;

        if (FAILED(hr = IIterator_HSTRING_get_Current(iterator, &line))) break;
        line_text = WindowsGetStringRawBuffer(line, &line_len);
        if (len + line_len + 2 + 1 > capacity)
        {
            WCHAR *grown;
            capacity = capacity ? capacity * 2 : 256;
            if (capacity < len + line_len + 3) capacity = len + line_len + 3;
            if (!(grown = realloc(buffer, capacity * sizeof(WCHAR))))
            {
                WindowsDeleteString(line);
                hr = E_OUTOFMEMORY;
                break;
            }
            buffer = grown;
        }
        if (line_len) memcpy(buffer + len, line_text, line_len * sizeof(WCHAR));
        len += line_len;
        buffer[len++] = '\r';
        buffer[len++] = '\n';
        WindowsDeleteString(line);
        hr = IIterator_HSTRING_MoveNext(iterator, &has_current);
    }
    IIterator_HSTRING_Release(iterator);
    if (FAILED(hr))
    {
        free(buffer);
        return hr;
    }
    if (!buffer && !(buffer = calloc(1, sizeof(WCHAR)))) return E_OUTOFMEMORY;
    buffer[len] = 0;
    *text = buffer;
    *length = len;
    return S_OK;
}

static HRESULT read_text(IStorageFile *file, UnicodeEncoding encoding, WCHAR **text, UINT32 *length)
{
    WCHAR *path;
    BYTE *data;
    UINT32 size;
    HRESULT hr;

    *text = NULL;
    *length = 0;
    if (FAILED(hr = storage_item_path((IUnknown *)file, &path))) return hr;
    if (SUCCEEDED(hr = storage_read_file(path, &data, &size)))
    {
        hr = decode_text(data, size, encoding, text, length);
        free(data);
        TRACE("read %u bytes (%u chars) from %ls, hr %#lx\n", size, *length, path, (unsigned long)hr);
    }
    else WARN("reading %ls failed, hr %#lx\n", path, (unsigned long)hr);
    free(path);
    return hr;
}

/* ------------------------------------------------------------------------
 * Factory: IActivationFactory + IFileIOStatics
 * ------------------------------------------------------------------------ */
struct fileio_factory
{
    IActivationFactory IActivationFactory_iface;
    IFileIOStatics IFileIOStatics_iface;
    LONG ref;
};

static const struct iface_entry fileio_factory_table[] =
{
    IFACE_ENTRY(struct fileio_factory, IActivationFactory),
    IFACE_ENTRY(struct fileio_factory, IFileIOStatics),
};

DEFINE_PRIMARY_IINSPECTABLE(fileio_factory, IActivationFactory, struct fileio_factory, fileio_factory_table,
                            L"Windows.Storage.FileIO", STATIC_OBJECT_DESTROY)

static HRESULT STDMETHODCALLTYPE fileio_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    FIXME("FileIO is a static class, returning E_NOTIMPL\n");
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl fileio_factory_vtbl =
{
    fileio_factory_QueryInterface,
    fileio_factory_AddRef,
    fileio_factory_Release,
    fileio_factory_GetIids,
    fileio_factory_GetRuntimeClassName,
    fileio_factory_GetTrustLevel,
    fileio_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(fileio, IFileIOStatics, struct fileio_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE fileio_ReadTextWithEncodingAsync(IFileIOStatics *iface, IStorageFile *file, UnicodeEncoding encoding,
                                                                 IAsyncOperation_HSTRING **operation)
{
    WCHAR *text = NULL;
    UINT32 length = 0;
    HSTRING result = NULL;
    HRESULT hr;

    TRACE("file %p, encoding %d\n", file, encoding);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file) return E_INVALIDARG;
    if (SUCCEEDED(hr = read_text(file, encoding, &text, &length))) hr = WindowsCreateString(text, length, &result);
    free(text);
    return storage_async_hstring(&IID_IAsyncOperation_HSTRING, async_hstring_name, hr, result, (void **)operation);
}

static HRESULT STDMETHODCALLTYPE fileio_ReadTextAsync(IFileIOStatics *iface, IStorageFile *file, IAsyncOperation_HSTRING **operation)
{
    return fileio_ReadTextWithEncodingAsync(iface, file, UnicodeEncoding_Utf8, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_WriteTextWithEncodingAsync(IFileIOStatics *iface, IStorageFile *file, HSTRING contents,
                                                                  UnicodeEncoding encoding, IAsyncAction **operation)
{
    UINT32 length = 0;
    const WCHAR *text = WindowsGetStringRawBuffer(contents, &length);

    TRACE("file %p, %u chars, encoding %d\n", file, length, encoding);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file) return E_INVALIDARG;
    return storage_async_action(write_text(file, text, length, encoding, FALSE), operation);
}

static HRESULT STDMETHODCALLTYPE fileio_WriteTextAsync(IFileIOStatics *iface, IStorageFile *file, HSTRING contents, IAsyncAction **operation)
{
    return fileio_WriteTextWithEncodingAsync(iface, file, contents, UnicodeEncoding_Utf8, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_AppendTextWithEncodingAsync(IFileIOStatics *iface, IStorageFile *file, HSTRING contents,
                                                                   UnicodeEncoding encoding, IAsyncAction **operation)
{
    UINT32 length = 0;
    const WCHAR *text = WindowsGetStringRawBuffer(contents, &length);

    TRACE("file %p, %u chars, encoding %d\n", file, length, encoding);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file) return E_INVALIDARG;
    return storage_async_action(write_text(file, text, length, encoding, TRUE), operation);
}

static HRESULT STDMETHODCALLTYPE fileio_AppendTextAsync(IFileIOStatics *iface, IStorageFile *file, HSTRING contents, IAsyncAction **operation)
{
    return fileio_AppendTextWithEncodingAsync(iface, file, contents, UnicodeEncoding_Utf8, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_ReadLinesWithEncodingAsync(IFileIOStatics *iface, IStorageFile *file, UnicodeEncoding encoding,
                                                                  void **operation)
{
    WCHAR *text = NULL, *p, *start;
    UINT32 length = 0, count = 0, capacity = 0;
    HSTRING *lines = NULL;
    IVector_HSTRING *vector = NULL;
    HRESULT hr;

    TRACE("file %p, encoding %d\n", file, encoding);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file) return E_INVALIDARG;

    if (SUCCEEDED(hr = read_text(file, encoding, &text, &length)))
    {
        start = p = text;
        while (SUCCEEDED(hr) && p <= text + length)
        {
            if (p == text + length || *p == '\n' || *p == '\r')
            {
                /* the text after the final line terminator is not an extra line */
                if (p < text + length || p > start)
                {
                    if (count == capacity)
                    {
                        HSTRING *grown = realloc(lines, (capacity = capacity ? capacity * 2 : 64) * sizeof(*lines));
                        if (!grown)
                        {
                            hr = E_OUTOFMEMORY;
                            break;
                        }
                        lines = grown;
                    }
                    if (FAILED(hr = WindowsCreateString(start, (UINT32)(p - start), &lines[count]))) break;
                    count++;
                }
                if (p < text + length && p[0] == '\r' && p[1] == '\n') p++;
                start = p + 1;
            }
            p++;
        }
        if (SUCCEEDED(hr)) hr = hstring_vector_create(lines, count, &vector);
        while (count) WindowsDeleteString(lines[--count]);
        free(lines);
        free(text);
    }
    return storage_async_unknown(&IID_IAsyncOperation_IVector_HSTRING, async_lines_name, hr, (IUnknown *)vector, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_ReadLinesAsync(IFileIOStatics *iface, IStorageFile *file, void **operation)
{
    return fileio_ReadLinesWithEncodingAsync(iface, file, UnicodeEncoding_Utf8, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_WriteLinesWithEncodingAsync(IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines,
                                                                   UnicodeEncoding encoding, IAsyncAction **operation)
{
    WCHAR *text;
    UINT32 length;
    HRESULT hr;

    TRACE("file %p, lines %p, encoding %d\n", file, lines, encoding);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file || !lines) return E_INVALIDARG;
    if (FAILED(hr = join_lines(lines, &text, &length))) return hr;
    hr = write_text(file, text, length, encoding, FALSE);
    free(text);
    return storage_async_action(hr, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_WriteLinesAsync(IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines,
                                                       IAsyncAction **operation)
{
    return fileio_WriteLinesWithEncodingAsync(iface, file, lines, UnicodeEncoding_Utf8, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_AppendLinesWithEncodingAsync(IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines,
                                                                    UnicodeEncoding encoding, IAsyncAction **operation)
{
    WCHAR *text;
    UINT32 length;
    HRESULT hr;

    TRACE("file %p, lines %p, encoding %d\n", file, lines, encoding);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file || !lines) return E_INVALIDARG;
    if (FAILED(hr = join_lines(lines, &text, &length))) return hr;
    hr = write_text(file, text, length, encoding, TRUE);
    free(text);
    return storage_async_action(hr, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_AppendLinesAsync(IFileIOStatics *iface, IStorageFile *file, IIterable_HSTRING *lines,
                                                        IAsyncAction **operation)
{
    return fileio_AppendLinesWithEncodingAsync(iface, file, lines, UnicodeEncoding_Utf8, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_ReadBufferAsync(IFileIOStatics *iface, IStorageFile *file, IAsyncOperation_IBuffer **operation)
{
    WCHAR *path;
    BYTE *data = NULL, *dest;
    UINT32 size = 0;
    IBuffer *buffer = NULL;
    HRESULT hr;

    TRACE("file %p\n", file);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file) return E_INVALIDARG;
    if (FAILED(hr = storage_item_path((IUnknown *)file, &path))) return hr;
    if (SUCCEEDED(hr = storage_read_file(path, &data, &size)) && SUCCEEDED(hr = buffer_create(size, &buffer)))
    {
        if (SUCCEEDED(hr = buffer_bytes(buffer, &dest, NULL, NULL)))
        {
            memcpy(dest, data, size);
            hr = IBuffer_put_Length(buffer, size);
        }
        if (FAILED(hr))
        {
            IBuffer_Release(buffer);
            buffer = NULL;
        }
    }
    TRACE("read %u bytes from %ls, hr %#lx\n", size, path, (unsigned long)hr);
    free(data);
    free(path);
    return storage_async_unknown(&IID_IAsyncOperation_IBuffer, async_buffer_name, hr, (IUnknown *)buffer, (void **)operation);
}

static HRESULT STDMETHODCALLTYPE fileio_WriteBytesAsync(IFileIOStatics *iface, IStorageFile *file, UINT32 size, BYTE *bytes,
                                                       IAsyncAction **operation)
{
    WCHAR *path;
    HRESULT hr;

    TRACE("file %p, %u bytes\n", file, size);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file || (size && !bytes)) return E_INVALIDARG;
    if (FAILED(hr = storage_item_path((IUnknown *)file, &path))) return hr;
    hr = storage_write_file(path, bytes, size, FALSE);
    if (FAILED(hr)) WARN("writing %u bytes to %ls failed, hr %#lx\n", size, path, (unsigned long)hr);
    free(path);
    return storage_async_action(hr, operation);
}

static HRESULT STDMETHODCALLTYPE fileio_WriteBufferAsync(IFileIOStatics *iface, IStorageFile *file, IBuffer *buffer, IAsyncAction **operation)
{
    BYTE *data;
    UINT32 length;
    HRESULT hr;

    TRACE("file %p, buffer %p\n", file, buffer);
    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!file || !buffer) return E_INVALIDARG;
    if (FAILED(hr = buffer_bytes(buffer, &data, &length, NULL))) return hr;
    return fileio_WriteBytesAsync(iface, file, length, data, operation);
}

static const IFileIOStaticsVtbl fileio_vtbl =
{
    fileio_QueryInterface,
    fileio_AddRef,
    fileio_Release,
    fileio_GetIids,
    fileio_GetRuntimeClassName,
    fileio_GetTrustLevel,
    fileio_ReadTextAsync,
    fileio_ReadTextWithEncodingAsync,
    fileio_WriteTextAsync,
    fileio_WriteTextWithEncodingAsync,
    fileio_AppendTextAsync,
    fileio_AppendTextWithEncodingAsync,
    fileio_ReadLinesAsync,
    fileio_ReadLinesWithEncodingAsync,
    fileio_WriteLinesAsync,
    fileio_WriteLinesWithEncodingAsync,
    fileio_AppendLinesAsync,
    fileio_AppendLinesWithEncodingAsync,
    fileio_ReadBufferAsync,
    fileio_WriteBufferAsync,
    fileio_WriteBytesAsync,
};

static struct fileio_factory fileio_factory_object =
{
    {&fileio_factory_vtbl},
    {&fileio_vtbl},
    1,
};

IActivationFactory *storage_fileio_factory = &fileio_factory_object.IActivationFactory_iface;
