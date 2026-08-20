import React, { useState, useEffect, useContext } from 'react';
import { useToast } from '../../components/Toast';
import api from '../../api/api';
import { AuthContext } from '../../context/AuthContext';

export default function FacultyPortal() {
    const { addToast } = useToast();
    const { user } = useContext(AuthContext);
    const [courses, setCourses] = useState([]);
    const [selectedCourse, setSelectedCourse] = useState('');
    const [roster, setRoster] = useState([]);
    const [grades, setGrades] = useState({});
    const [pendingBatches, setPendingBatches] = useState([]);
    
    useEffect(() => {
        // Fetch courses for this instructor
        api.get('/api/courses/catalog')
            .then(data => {
                const instructorCourses = (Array.isArray(data) ? data : []).filter(c => c.instructorId === user?.id);
                setCourses(instructorCourses);
            })
            .catch(err => {
                addToast('Failed to load courses', 'error');
            });
    }, [user]);

    useEffect(() => {
        if (!selectedCourse) {
            setRoster([]);
            setPendingBatches([]);
            setGrades({});
            setBatchToPublish('');
            return;
        }

        api.post(`/api/roster`, { courseId: selectedCourse })
            .then(res => {
                // The api wrapper unwraps response.data.data for us!
                const fetchedRoster = Array.isArray(res) ? res : [];
                setRoster(fetchedRoster);
                
                // Initialize grades state for the roster
                const initialGrades = {};
                fetchedRoster.forEach(s => {
                    initialGrades[s.studentId] = '';
                });
                setGrades(initialGrades);
            })
            .catch(err => {
                addToast('Failed to load roster', 'error');
            });

        api.get(`/api/academic/grades/pending?courseId=${selectedCourse}`)
            .then(res => {
                const fetchedBatches = Array.isArray(res) ? res : [];
                setPendingBatches(fetchedBatches);
            })
            .catch(err => console.error("Failed to load pending batches", err));

        setBatchToPublish('');
    }, [selectedCourse]);

    const handleCSVUpload = (e) => {
        const file = e.target.files[0];
        if (!file) return;

        const reader = new FileReader();
        reader.onload = (event) => {
            const csv = event.target.result;
            const lines = csv.split('\n');
            const newGrades = { ...grades };
            
            lines.forEach((line, index) => {
                if (index === 0) return; // Skip header
                const [studentId, grade] = line.split(',');
                if (studentId && grade) {
                    newGrades[studentId.trim()] = grade.trim();
                }
            });
            
            setGrades(newGrades);
            addToast("CSV Upload parsed successfully", "success");
        };
        reader.readAsText(file);
    };

    const [batchToPublish, setBatchToPublish] = useState('');

    const validateBatch = async () => {
        const gradesPayload = Object.entries(grades)
            .filter(([_, grade]) => grade.trim() !== '')
            .map(([studentId, grade]) => ({
                studentId,
                courseId: selectedCourse,
                grade: grade.toUpperCase()
            }));

        if (gradesPayload.length === 0) {
            addToast("No grades to validate", "error");
            return;
        }

        try {
            const batchId = Math.floor(Math.random() * 10000);
            await api.post('/api/academic/grades/process', {
                batchId: batchId,
                grades: gradesPayload
            });
            addToast(`Batch ${batchId} submitted for validation. Check notifications for approval.`, "success");
            // Refresh pending batches
            api.get(`/api/academic/grades/pending?courseId=${selectedCourse}`)
                .then(res => {
                    const fetchedBatches = Array.isArray(res) ? res : [];
                    setPendingBatches(fetchedBatches);
                });
        } catch (err) {
            addToast(typeof err === 'string' ? err : "Validation failed", "error");
        }
    };

    const publishBatch = async () => {
        if (!batchToPublish) {
            addToast("Select a Batch ID to publish", "error");
            return;
        }
        try {
            await api.post('/api/academic/grades/publish', {
                batchId: parseInt(batchToPublish)
            });
            addToast(`Batch ${batchToPublish} published successfully!`, "success");
            setBatchToPublish('');
            // Refresh pending batches
            api.get(`/api/academic/grades/pending?courseId=${selectedCourse}`)
                .then(res => {
                    const fetchedBatches = Array.isArray(res) ? res : [];
                    setPendingBatches(fetchedBatches);
                });
        } catch (err) {
            addToast(typeof err === 'string' ? err : "Failed to publish batch", "error");
        }
    };

    return (
        <div className="bg-white p-6 rounded-lg shadow min-h-[70vh]">
            <h2 className="text-2xl font-bold mb-6 border-b pb-2">Faculty Portal</h2>
            <div className="mb-6 flex gap-4 items-center">
                <label className="font-bold">Select Assigned Course:</label>
                <select className="border p-2 rounded w-64" value={selectedCourse} onChange={e=>setSelectedCourse(e.target.value)}>
                    <option value="">-- Choose Course --</option>
                    {courses.map(c => {
                        const cId = c.id || c.courseId || c.code;
                        return <option key={cId} value={cId}>{cId} - {c.title || c.name}</option>;
                    })}
                </select>
            </div>

            <div className="flex gap-4 mb-8 p-4 bg-blue-50 rounded-lg items-center">
                <select 
                    value={batchToPublish}
                    onChange={(e) => setBatchToPublish(e.target.value)}
                    className="border p-2 rounded flex-1 bg-white"
                >
                    <option value="">-- Select Pending Batch to Publish --</option>
                    {pendingBatches.map(b => (
                        <option key={b.batchId} value={b.batchId}>
                            Batch {b.batchId} (Course: {b.courseId})
                        </option>
                    ))}
                </select>
                <button 
                    onClick={publishBatch}
                    className="bg-green-600 text-white px-4 py-2 rounded hover:bg-green-700"
                >
                    Publish Batch
                </button>
            </div>

            {selectedCourse && (
                <div className="grid grid-cols-2 gap-8">
                    <div>
                        <h3 className="font-bold text-lg mb-4 bg-gray-100 p-2 rounded">Course Roster</h3>
                        <ul className="space-y-2 border p-4 rounded">
                            {roster.length === 0 ? (
                                <li className="text-gray-500 italic">No students enrolled yet.</li>
                            ) : roster.map(s => (
                                <li key={s.studentId} className="flex justify-between border-b pb-2 last:border-0 last:pb-0">
                                    <span>{s.name || 'Unknown'} ({s.studentId})</span> 
                                    {s.email && <a href={`mailto:${s.email}`} className="text-blue-600 text-sm">{s.email}</a>}
                                </li>
                            ))}
                        </ul>
                    </div>
                    <div>
                        <h3 className="font-bold text-lg mb-4 bg-gray-100 p-2 rounded flex justify-between items-center">
                            Batch Grade Submission
                            <label className="text-sm bg-blue-600 text-white px-2 py-1 rounded cursor-pointer hover:bg-blue-700">
                                Upload CSV
                                <input type="file" className="hidden" accept=".csv" onChange={handleCSVUpload}/>
                            </label>
                        </h3>
                        <table className="w-full border mb-4">
                            <thead><tr className="bg-gray-200"><th className="p-2">Student</th><th className="p-2">Letter Grade (A-F)</th></tr></thead>
                            <tbody>
                                {roster.length === 0 ? (
                                    <tr>
                                        <td colSpan="2" className="p-4 text-center text-gray-500 italic">No students to grade</td>
                                    </tr>
                                ) : roster.map(s => (
                                    <tr key={s.studentId}>
                                        <td className="p-2 border-t text-center">{s.name || 'Unknown'} ({s.studentId})</td>
                                        <td className="p-2 border-t text-center">
                                            <input type="text" maxLength="1" className="border w-12 text-center p-1 uppercase" 
                                                value={grades[s.studentId] || ''} 
                                                onChange={e=>setGrades({...grades, [s.studentId]: e.target.value})} 
                                            />
                                        </td>
                                    </tr>
                                ))}
                            </tbody>
                        </table>
                        <button onClick={validateBatch} className="w-full bg-blue-600 text-white py-2 rounded hover:bg-blue-700">Validate Batch</button>
                    </div>
                </div>
            )}
        </div>
    );
}
