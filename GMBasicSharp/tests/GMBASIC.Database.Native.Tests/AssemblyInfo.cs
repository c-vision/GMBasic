// FILE: Basic.Database.Native.Tests.AssemblyInfo
// I test di questo progetto usano il MOTORE C CONDIVISO (handle/area corrente e lock sono
// stato di processo): in parallelo si rubano l'area corrente e i file temporanei, con
// fallimenti intermittenti (osservato con le classi ISAM/DBF/ExportImport insieme).
[assembly: Xunit.CollectionBehavior(DisableTestParallelization = true)]
