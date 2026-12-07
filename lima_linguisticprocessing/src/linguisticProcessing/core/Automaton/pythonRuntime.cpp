// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "pythonRuntime.h"

#include "linguisticProcessing/LinguisticProcessingCommon.h"
#include "common/tools/FileUtils.h"

#include <QtCore/QDir>
#include <QtCore/QStringList>

#include <cstddef>
#include <cstdlib>
#include <mutex>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace Lima {
namespace LinguisticProcessing {
namespace Automaton {
namespace Python {

namespace {

// Python objects are opaque: Python.h is not used (see pythonRuntime.h)
using PyObj = void;
using PySsize = std::ptrdiff_t;

// The Python side: conversions, function lookup and exception capture. All
// the values given back to C++ are str, in tuples.
const char* const BOOTSTRAP = R"PY(
import datetime
import importlib
import os
import sys
import traceback
import types

_functions = {}
_failures = set()
_reported = set()


def _setup(paths, embedded):
    for path in paths:
        if path and path not in sys.path:
            sys.path.append(path)
    venv = os.environ.get("VIRTUAL_ENV")
    if embedded and venv:
        import glob
        import site

        version = "python%d.%d" % sys.version_info[:2]
        for directory in glob.glob(
            os.path.join(venv, "lib", version, "site-packages")
        ) + glob.glob(os.path.join(venv, "Lib", "site-packages")):
            site.addsitedir(directory)


def _resolve(spec):
    function = _functions.get(spec)
    if function is not None:
        return function
    try:
        if ":" in spec:
            module, _, name = spec.partition(":")
        else:
            module, _, name = spec.rpartition(".")
        if not module or not name:
            raise ValueError(
                "invalid Python function %r: 'module:function' expected" % spec
            )
        function = importlib.import_module(module)
        for part in name.split("."):
            function = getattr(function, part)
        if not callable(function):
            raise TypeError("%r is not callable" % spec)
    except Exception:
        # imported once: a missing module is reported once, not at each match
        _failures.add(spec)
        raise
    _functions[spec] = function
    return function


def _error(spec):
    if spec in _reported:
        return ""
    _reported.add(spec)
    return traceback.format_exc()


def _token(t):
    return types.SimpleNamespace(
        text=t[0], lemma=t[1], pos=t[2], position=t[3], length=t[4]
    )


def _value(v):
    if isinstance(v, bool):
        return ("i", str(int(v)))
    if isinstance(v, int):
        if -(2**31) <= v < 2**31:
            return ("i", str(v))
        return ("s", str(v))
    if isinstance(v, float):
        return ("f", repr(v))
    if isinstance(v, datetime.datetime):
        return ("s", v.isoformat())
    if isinstance(v, datetime.date):
        return ("d", v.isoformat())
    if isinstance(v, datetime.time):
        return ("t", v.strftime("%H:%M:%S"))
    return ("s", str(v))


def constraint(spec, tokens):
    if spec in _failures:
        return ("error", "")
    try:
        result = _resolve(spec)(*[_token(t) for t in tokens])
        return ("true" if result else "false", "")
    except Exception:
        return ("error", _error(spec))


def action(spec, match, tokens, features, stored):
    if spec in _failures:
        return ("error", "", ())
    try:
        before = dict(features)
        m = types.SimpleNamespace(
            text=match[0],
            type=match[1],
            language=match[2],
            position=match[3],
            length=match[4],
            tokens=[_token(t) for t in tokens],
            features=dict(before),
            stored_features=types.MappingProxyType(dict(stored)),
        )
        result = _resolve(spec)(m)
        after = m.features
        changes = []
        for name in before:
            if name not in after:
                changes.append((name, "x", ""))
        for name, value in after.items():
            if name not in before or value != before[name]:
                kind, text = _value(value)
                changes.append((str(name), kind, text))
        return ("false" if result is False else "true", "", tuple(changes))
    except Exception:
        return ("error", _error(spec), ())
)PY";

struct Api
{
  int (*Py_IsInitialized)() = nullptr;
  void (*Py_InitializeEx)(int) = nullptr;
  void* (*PyEval_SaveThread)() = nullptr;
  int (*PyGILState_Ensure)() = nullptr;
  void (*PyGILState_Release)(int) = nullptr;
  PyObj* (*PyImport_ImportModule)(const char*) = nullptr;
  PyObj* (*PyObject_GetAttrString)(PyObj*, const char*) = nullptr;
  PyObj* (*PyObject_CallObject)(PyObj*, PyObj*) = nullptr;
  PyObj* (*Py_BuildValue)(const char*, ...) = nullptr;
  PyObj* (*PyDict_New)() = nullptr;
  PyObj* (*PyDict_GetItemString)(PyObj*, const char*) = nullptr;
  PyObj* (*PyTuple_New)(PySsize) = nullptr;
  int (*PyTuple_SetItem)(PyObj*, PySsize, PyObj*) = nullptr;
  PyObj* (*PyTuple_GetItem)(PyObj*, PySsize) = nullptr;
  PySsize (*PyTuple_Size)(PyObj*) = nullptr;
  PyObj* (*PyUnicode_AsUTF8String)(PyObj*) = nullptr;
  char* (*PyBytes_AsString)(PyObj*) = nullptr;
  void (*Py_DecRef)(PyObj*) = nullptr;
  void (*PyErr_Print)() = nullptr;
  void (*PyErr_Clear)() = nullptr;
};

#ifdef _WIN32
using LibHandle = HMODULE;
void* findSymbol(LibHandle lib, const char* name)
{
  return reinterpret_cast<void*>(GetProcAddress(lib, name));
}
#else
using LibHandle = void*;
void* findSymbol(LibHandle lib, const char* name)
{
  return dlsym(lib, name);
}
#endif

/** Finds the Python library: the one of the running process if any, else the
 * first one that loads. Fills @p tried with the names tried. The handle is not
 * tested against null: RTLD_DEFAULT is null with glibc. */
bool findPython(QStringList& tried, LibHandle& lib)
{
  QStringList candidates;
  auto fromEnv = qEnvironmentVariable("LIMA_PYTHON_LIBRARY");
  if (!fromEnv.isEmpty())
    candidates << fromEnv;
#ifdef LIMA_PYTHON_LIBRARY_DEFAULT
  candidates << QString::fromUtf8(LIMA_PYTHON_LIBRARY_DEFAULT);
#endif

#ifdef _WIN32
  // python3.dll, the stable ABI library, is loaded in a Python process by
  // the abi3 aymara extension
  lib = GetModuleHandleW(L"python3.dll");
  if (lib != nullptr)
    return true;
  candidates << "python3.dll";
  for (int minor = 20; minor >= 8; --minor)
    candidates << QString("python3%1.dll").arg(minor);
  for (const auto& candidate: candidates)
  {
    tried << candidate;
    lib = LoadLibraryW(reinterpret_cast<const wchar_t*>(
        QDir::toNativeSeparators(candidate).utf16()));
    if (lib != nullptr)
      return true;
  }
#else
  // In a Python process, the interpreter symbols are already there: loading
  // another Python library would break it
  if (dlsym(RTLD_DEFAULT, "Py_IsInitialized") != nullptr)
  {
    lib = RTLD_DEFAULT;
    return true;
  }
  for (int minor = 20; minor >= 8; --minor)
  {
#ifdef __APPLE__
    candidates << QString("libpython3.%1.dylib").arg(minor);
#else
    candidates << QString("libpython3.%1.so.1.0").arg(minor)
               << QString("libpython3.%1.so").arg(minor);
#endif
  }
#ifndef __APPLE__
  candidates << "libpython3.so";
#endif
  for (const auto& candidate: candidates)
  {
    tried << candidate;
    // global: the extension modules of the standard library use the symbols
    // of libpython without being linked with it
    lib = dlopen(candidate.toUtf8().constData(), RTLD_NOW | RTLD_GLOBAL);
    if (lib != nullptr)
      return true;
  }
#endif
  return false;
}

template <typename F>
bool resolve(LibHandle lib, F& function, const char* name, QStringList& missing)
{
  function = reinterpret_cast<F>(findSymbol(lib, name));
  if (function == nullptr)
    missing << name;
  return function != nullptr;
}

/** The Python interpreter, initialized at its first use, never finalized: in
 * a Python process, the interpreter is finalized before the static objects of
 * LIMA are destroyed. The Python objects held are thus never released. */
class Runtime
{
public:
  static Runtime& instance()
  {
    static Runtime* runtime = new Runtime();
    return *runtime;
  }

  bool ok() const { return m_ok; }
  /** The reason why Python is not available, once (empty afterwards) */
  std::string takeError()
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::string error;
    std::swap(error, m_error);
    return error;
  }

  Api api;
  PyObj* constraintFunction = nullptr;
  PyObj* actionFunction = nullptr;

private:
  Runtime() { init(); }
  void init();
  bool bootstrap(bool embedded);

  bool m_ok = false;
  std::string m_error;
  std::mutex m_mutex;
};

/** Holds the GIL, from any thread */
class Gil
{
public:
  explicit Gil(const Api& api) : m_api(api), m_state(api.PyGILState_Ensure()) {}
  ~Gil() { m_api.PyGILState_Release(m_state); }
  Gil(const Gil&) = delete;
  Gil& operator=(const Gil&) = delete;

private:
  const Api& m_api;
  int m_state;
};

void Runtime::init()
{
  QStringList tried;
  LibHandle lib = nullptr;
  if (!findPython(tried, lib))
  {
    m_error = QString("no Python library found (tried %1). Set "
                      "LIMA_PYTHON_LIBRARY to the path of the Python library "
                      "(libpython3.X.so, libpython3.X.dylib or python3.dll).")
                  .arg(tried.join(", ")).toStdString();
    return;
  }
  QStringList missing;
  resolve(lib, api.Py_IsInitialized, "Py_IsInitialized", missing);
  resolve(lib, api.Py_InitializeEx, "Py_InitializeEx", missing);
  resolve(lib, api.PyEval_SaveThread, "PyEval_SaveThread", missing);
  resolve(lib, api.PyGILState_Ensure, "PyGILState_Ensure", missing);
  resolve(lib, api.PyGILState_Release, "PyGILState_Release", missing);
  resolve(lib, api.PyImport_ImportModule, "PyImport_ImportModule", missing);
  resolve(lib, api.PyObject_GetAttrString, "PyObject_GetAttrString", missing);
  resolve(lib, api.PyObject_CallObject, "PyObject_CallObject", missing);
  resolve(lib, api.Py_BuildValue, "Py_BuildValue", missing);
  resolve(lib, api.PyDict_New, "PyDict_New", missing);
  resolve(lib, api.PyDict_GetItemString, "PyDict_GetItemString", missing);
  resolve(lib, api.PyTuple_New, "PyTuple_New", missing);
  resolve(lib, api.PyTuple_SetItem, "PyTuple_SetItem", missing);
  resolve(lib, api.PyTuple_GetItem, "PyTuple_GetItem", missing);
  resolve(lib, api.PyTuple_Size, "PyTuple_Size", missing);
  resolve(lib, api.PyUnicode_AsUTF8String, "PyUnicode_AsUTF8String", missing);
  resolve(lib, api.PyBytes_AsString, "PyBytes_AsString", missing);
  resolve(lib, api.Py_DecRef, "Py_DecRef", missing);
  resolve(lib, api.PyErr_Print, "PyErr_Print", missing);
  resolve(lib, api.PyErr_Clear, "PyErr_Clear", missing);
  if (!missing.isEmpty())
  {
    m_error = QString("the Python library %1 lacks %2")
                  .arg(tried.isEmpty() ? QString("of the process") : tried.last(),
                       missing.join(", ")).toStdString();
    return;
  }

  bool embedded = false;
  if (!api.Py_IsInitialized())
  {
    // 0: Python does not handle the signals of LIMA's program
    api.Py_InitializeEx(0);
    // the GIL is taken again by each call, from whatever thread
    api.PyEval_SaveThread();
    embedded = true;
  }
  m_ok = bootstrap(embedded);
}

bool Runtime::bootstrap(bool embedded)
{
  Gil gil(api);
  auto builtins = api.PyImport_ImportModule("builtins");
  auto exec = builtins ? api.PyObject_GetAttrString(builtins, "exec") : nullptr;
  auto globals = api.PyDict_New();
  PyObj* result = nullptr;
  if (exec != nullptr && globals != nullptr)
  {
    auto args = api.Py_BuildValue("(sO)", BOOTSTRAP, globals);
    if (args != nullptr)
    {
      result = api.PyObject_CallObject(exec, args);
      api.Py_DecRef(args);
    }
  }
  if (result == nullptr)
  {
    api.PyErr_Print();
    m_error = "the initialization of the Python ModEx functions failed";
    return false;
  }
  api.Py_DecRef(result);

  // The package directories: a ModEx package can hold its Python modules
  auto packages = Common::Misc::modexPackagesDirectories();
  auto paths = api.PyTuple_New(packages.size());
  for (int i = 0; i < packages.size(); ++i)
    api.PyTuple_SetItem(paths, i, api.Py_BuildValue(
        "s", QDir::toNativeSeparators(packages[i]).toUtf8().constData()));
  auto setup = api.PyDict_GetItemString(globals, "_setup");
  auto args = api.Py_BuildValue("(Ni)", paths, embedded ? 1 : 0);
  result = setup != nullptr && args != nullptr
      ? api.PyObject_CallObject(setup, args) : nullptr;
  if (args != nullptr)
    api.Py_DecRef(args);
  if (result == nullptr)
  {
    api.PyErr_Print();
    m_error = "the initialization of the Python ModEx functions failed";
    return false;
  }
  api.Py_DecRef(result);

  // borrowed from globals, which is kept for the life of the process
  constraintFunction = api.PyDict_GetItemString(globals, "constraint");
  actionFunction = api.PyDict_GetItemString(globals, "action");
  return constraintFunction != nullptr && actionFunction != nullptr;
}

/** A new reference to a str of @p s */
PyObj* str(const Api& api, const std::string& s)
{
  return api.Py_BuildValue("s", s.c_str());
}

std::string toString(const Api& api, PyObj* o)
{
  if (o == nullptr)
    return {};
  auto bytes = api.PyUnicode_AsUTF8String(o);
  if (bytes == nullptr)
  {
    api.PyErr_Clear();
    return {};
  }
  std::string s(api.PyBytes_AsString(bytes));
  api.Py_DecRef(bytes);
  return s;
}

PyObj* tokensTuple(const Api& api, const std::vector<TokenInfo>& tokens)
{
  auto tuple = api.PyTuple_New(tokens.size());
  for (std::size_t i = 0; i < tokens.size(); ++i)
  {
    const auto& t = tokens[i];
    api.PyTuple_SetItem(tuple, i, api.Py_BuildValue(
        "(sssKK)", t.text.c_str(), t.lemma.c_str(), t.pos.c_str(),
        static_cast<unsigned long long>(t.position),
        static_cast<unsigned long long>(t.length)));
  }
  return tuple;
}

PyObj* featuresTuple(const Api& api,
                     const std::vector<std::pair<std::string, std::string>>& features)
{
  auto tuple = api.PyTuple_New(features.size());
  for (std::size_t i = 0; i < features.size(); ++i)
    api.PyTuple_SetItem(tuple, i, api.Py_BuildValue(
        "(ss)", features[i].first.c_str(), features[i].second.c_str()));
  return tuple;
}

/** Calls @p function with @p args (stolen) and reads the (status, message,
 * [changes]) result */
CallResult call(const Api& api, PyObj* function, PyObj* args)
{
  CallResult result;
  if (args == nullptr)
  {
    api.PyErr_Print();
    result.message = "cannot convert the arguments of the Python function";
    return result;
  }
  auto value = api.PyObject_CallObject(function, args);
  api.Py_DecRef(args);
  if (value == nullptr)
  {
    // the user exceptions are caught on the Python side: this is a fatal one
    api.PyErr_Print();
    result.message = "the Python function raised a fatal exception";
    return result;
  }
  auto status = toString(api, api.PyTuple_GetItem(value, 0));
  result.status = status == "true" ? Status::True
      : status == "false" ? Status::False : Status::Error;
  result.message = toString(api, api.PyTuple_GetItem(value, 1));
  if (api.PyTuple_Size(value) > 2)
  {
    auto changes = api.PyTuple_GetItem(value, 2);
    auto n = api.PyTuple_Size(changes);
    for (PySsize i = 0; i < n; ++i)
    {
      auto change = api.PyTuple_GetItem(changes, i);
      auto kind = toString(api, api.PyTuple_GetItem(change, 1));
      result.changes.push_back({toString(api, api.PyTuple_GetItem(change, 0)),
                                kind.empty() ? 's' : kind[0],
                                toString(api, api.PyTuple_GetItem(change, 2))});
    }
  }
  api.Py_DecRef(value);
  return result;
}

CallResult unavailable(Runtime& runtime)
{
  CallResult result;
  auto error = runtime.takeError();
  if (!error.empty())
    result.message = "Python is not available: " + error;
  return result;
}

} // namespace

CallResult callConstraint(const std::string& spec,
                          const std::vector<TokenInfo>& tokens)
{
  auto& runtime = Runtime::instance();
  if (!runtime.ok())
    return unavailable(runtime);
  const auto& api = runtime.api;
  Gil gil(api);
  return call(api, runtime.constraintFunction,
              api.Py_BuildValue("(NN)", str(api, spec), tokensTuple(api, tokens)));
}

CallResult callAction(const std::string& spec, const MatchInfo& match)
{
  auto& runtime = Runtime::instance();
  if (!runtime.ok())
    return unavailable(runtime);
  const auto& api = runtime.api;
  Gil gil(api);
  auto matchTuple = api.Py_BuildValue(
      "(sssKK)", match.text.c_str(), match.type.c_str(), match.language.c_str(),
      static_cast<unsigned long long>(match.position),
      static_cast<unsigned long long>(match.length));
  return call(api, runtime.actionFunction,
              api.Py_BuildValue("(NNNNN)", str(api, spec), matchTuple,
                                tokensTuple(api, match.tokens),
                                featuresTuple(api, match.features),
                                featuresTuple(api, match.storedFeatures)));
}

} // namespace Python
} // namespace Automaton
} // namespace LinguisticProcessing
} // namespace Lima
