// .NET SDK 10.0.402 does not include these namespaces in the implicit usings
// of a WPF (Microsoft.NET.Sdk) project. They were available before; keep them
// explicit so the launcher builds the same way on every SDK.
global using System.IO;
global using System.Net.Http;
